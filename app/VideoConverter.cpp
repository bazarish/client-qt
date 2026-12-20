// Bazarish project (c) 2026
#include "VideoConverter.hpp"
#include "Stories.hpp"

#include <QFile>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/channel_layout.h>
#include <libavutil/dict.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

namespace bazarish::app {
namespace {

using client::kMaxStoryVideoBytes;
using client::kMaxStoryVideoSeconds;

#ifdef Q_OS_ANDROID
constexpr char kVideoEncoder[] = "h264_mediacodec";
constexpr std::array<std::pair<const char*, const char*>, 0> kVideoOptions{};
#else
constexpr char kVideoEncoder[] = "libx264";
constexpr std::array<std::pair<const char*, const char*>, 1> kVideoOptions{{{"preset", "veryfast"}}};
#endif
constexpr char kAudioEncoder[] = "aac";
// FFmpeg demuxer names; a playlist, a concat list or an image sequence never opens.
constexpr char kInputFormats[] = "mov,mp4,m4a,3gp,3g2,mj2,matroska,webm,avi,mpegts,flv,ogg,asf,mpeg";
constexpr int kMaxShortSide = 720;
constexpr int kMaxChannels = 2;
constexpr std::int64_t kAudioBitRate = 128000;
constexpr std::int64_t kBitsPerByte = 8;
constexpr std::int64_t kBudgetPercent = 85;
constexpr std::int64_t kPercent = 100;
constexpr std::int64_t kVideoBitRate
    = static_cast<std::int64_t>(kMaxStoryVideoBytes) * kBitsPerByte / kMaxStoryVideoSeconds * kBudgetPercent / kPercent
    - kAudioBitRate;
constexpr int kBufferSeconds = 2;
constexpr int kCommonSampleRate = 48000;
constexpr int kLooseChunkSamples = 1024;
constexpr int kKeySeconds = 2;
constexpr int kIoBufferBytes = 64 * 1024;
constexpr double kProgressStep = 0.01;
constexpr AVRational kMillisecond{1, 1000};

struct FormatInputFree {
    void operator()(AVFormatContext* context) const { avformat_close_input(&context); }
};
struct FormatOutputFree {
    void operator()(AVFormatContext* context) const
    {
        avio_closep(&context->pb);
        avformat_free_context(context);
    }
};
struct CodecFree {
    void operator()(AVCodecContext* context) const { avcodec_free_context(&context); }
};
struct FrameFree {
    void operator()(AVFrame* frame) const { av_frame_free(&frame); }
};
struct PacketFree {
    void operator()(AVPacket* packet) const { av_packet_free(&packet); }
};
struct ScaleFree {
    void operator()(SwsContext* context) const { sws_freeContext(context); }
};
struct ResampleFree {
    void operator()(SwrContext* context) const { swr_free(&context); }
};
struct FifoFree {
    void operator()(AVAudioFifo* fifo) const { av_audio_fifo_free(fifo); }
};
struct IoFree {
    void operator()(AVIOContext* io) const
    {
        av_freep(&io->buffer);
        avio_context_free(&io);
    }
};
struct DictionaryFree {
    void operator()(AVDictionary* dictionary) const { av_dict_free(&dictionary); }
};

using FormatInput = std::unique_ptr<AVFormatContext, FormatInputFree>;
using FormatOutput = std::unique_ptr<AVFormatContext, FormatOutputFree>;
using Codec = std::unique_ptr<AVCodecContext, CodecFree>;
using Frame = std::unique_ptr<AVFrame, FrameFree>;
using Packet = std::unique_ptr<AVPacket, PacketFree>;
using Scale = std::unique_ptr<SwsContext, ScaleFree>;
using Resample = std::unique_ptr<SwrContext, ResampleFree>;
using Fifo = std::unique_ptr<AVAudioFifo, FifoFree>;
using Io = std::unique_ptr<AVIOContext, IoFree>;
using Dictionary = std::unique_ptr<AVDictionary, DictionaryFree>;

void check(const int result, const char* what)
{
    if (result >= 0) {
        return;
    }
    std::array<char, AV_ERROR_MAX_STRING_SIZE> text{};
    av_strerror(result, text.data(), text.size());
    throw std::runtime_error(std::string(what) + ": " + text.data());
}

template <typename T>
T* made(T* object, const char* what)
{
    if (object == nullptr) {
        throw std::runtime_error(std::string(what) + ": out of memory");
    }
    return object;
}

int readFile(void* opaque, std::uint8_t* buffer, const int size)
{
    const qint64 got = static_cast<QFile*>(opaque)->read(reinterpret_cast<char*>(buffer), size);
    if (got < 0) {
        return AVERROR(EIO);
    }
    return got == 0 ? AVERROR_EOF : static_cast<int>(got);
}

std::int64_t seekFile(void* opaque, const std::int64_t offset, const int whence)
{
    QFile& file = *static_cast<QFile*>(opaque);
    if (whence == AVSEEK_SIZE) {
        return file.size();
    }
    const int from = whence & ~AVSEEK_FORCE;
    const qint64 base = from == SEEK_SET ? 0 : from == SEEK_CUR ? file.pos() : file.size();
    return file.seek(base + offset) ? file.pos() : AVERROR(EIO);
}

class Input {
public:
    explicit Input(const QString& location)
        : file_(location)
    {
        if (!file_.open(QIODevice::ReadOnly)) {
            throw std::runtime_error("the video cannot be read: " + file_.errorString().toStdString());
        }
        auto* const buffer = static_cast<std::uint8_t*>(made(av_malloc(kIoBufferBytes), "input buffer"));
        io_.reset(avio_alloc_context(buffer, kIoBufferBytes, 0, &file_, readFile, nullptr, seekFile));
        if (!io_) {
            av_free(buffer);
            throw std::runtime_error("input: out of memory");
        }
        AVFormatContext* context = made(avformat_alloc_context(), "input");
        context->pb = io_.get();
        context->flags |= AVFMT_FLAG_CUSTOM_IO;
        context->format_whitelist = made(av_strdup(kInputFormats), "input formats");
        check(avformat_open_input(&context, nullptr, nullptr, nullptr), "the video cannot be opened");
        format_.reset(context);
        check(avformat_find_stream_info(format_.get(), nullptr), "the video cannot be read");
    }

    AVFormatContext* format() const { return format_.get(); }
    std::int64_t bytes() const { return file_.size(); }

private:
    QFile file_;
    Io io_;
    FormatInput format_;
};

std::optional<std::chrono::milliseconds> lengthOf(const AVFormatContext* format)
{
    if (format->duration == AV_NOPTS_VALUE || format->duration <= 0) {
        return std::nullopt;
    }
    return std::chrono::milliseconds(av_rescale_q(format->duration, AV_TIME_BASE_Q, kMillisecond));
}

Codec openDecoder(const AVStream* stream)
{
    const AVCodec* const codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (codec == nullptr) {
        throw std::runtime_error(std::string("no decoder for ") + avcodec_get_name(stream->codecpar->codec_id));
    }
    Codec decoder(made(avcodec_alloc_context3(codec), "decoder"));
    check(avcodec_parameters_to_context(decoder.get(), stream->codecpar), "decoder parameters");
    decoder->pkt_timebase = stream->time_base;
    check(avcodec_open2(decoder.get(), codec, nullptr), "the decoder cannot start");
    return decoder;
}

const AVCodec* encoderNamed(const char* name)
{
    const AVCodec* const codec = avcodec_find_encoder_by_name(name);
    if (codec == nullptr) {
        throw std::runtime_error(std::string("no encoder ") + name);
    }
    return codec;
}

AVPixelFormat softwareFormatOf(const AVCodecContext* context, const AVCodec* codec)
{
    const void* formats = nullptr;
    int count = 0;
    check(avcodec_get_supported_config(context, codec, AV_CODEC_CONFIG_PIX_FORMAT, 0, &formats, &count),
        "encoder formats");
    const auto* const list = static_cast<const AVPixelFormat*>(formats);
    for (int i = 0; list != nullptr && i < count; ++i) {
        const AVPixFmtDescriptor* const descriptor = av_pix_fmt_desc_get(list[i]);
        if (descriptor != nullptr && (descriptor->flags & AV_PIX_FMT_FLAG_HWACCEL) == 0) {
            return list[i];
        }
    }
    return AV_PIX_FMT_YUV420P;
}

int even(const int value)
{
    return std::max(2, value - value % 2);
}

class Writer {
public:
    explicit Writer(const QString& to)
    {
        AVFormatContext* context = nullptr;
        const QByteArray path = to.toUtf8();
        check(avformat_alloc_output_context2(&context, nullptr, "mp4", path.constData()), "output");
        format_.reset(context);
        check(avio_open(&format_->pb, path.constData(), AVIO_FLAG_WRITE), "the converted video cannot be written");
    }

    const AVFormatContext* format() const { return format_.get(); }

    AVStream* addStream(const AVCodecContext* encoder)
    {
        AVStream* const stream = made(avformat_new_stream(format_.get(), nullptr), "output stream");
        check(avcodec_parameters_from_context(stream->codecpar, encoder), "output stream parameters");
        stream->time_base = encoder->time_base;
        return stream;
    }

    void start()
    {
        AVDictionary* options = nullptr;
        check(av_dict_set(&options, "movflags", "+faststart", 0), "muxer options");
        const int started = avformat_write_header(format_.get(), &options);
        const Dictionary left(options);
        check(started, "the converted video cannot start");
    }

    void drain(AVCodecContext* encoder, const AVStream* stream, const AVFrame* frame)
    {
        check(avcodec_send_frame(encoder, frame), "encoding");
        while (true) {
            const int result = avcodec_receive_packet(encoder, packet_.get());
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) {
                return;
            }
            check(result, "encoding");
            av_packet_rescale_ts(packet_.get(), encoder->time_base, stream->time_base);
            packet_->stream_index = stream->index;
            check(av_interleaved_write_frame(format_.get(), packet_.get()), "writing");
        }
    }

    void finish() { check(av_write_trailer(format_.get()), "the converted video cannot be closed"); }

private:
    FormatOutput format_;
    Packet packet_{made(av_packet_alloc(), "packet")};
};

void markGlobalHeader(AVCodecContext* encoder, const Writer& writer)
{
    if ((writer.format()->oformat->flags & AVFMT_GLOBALHEADER) != 0) {
        encoder->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
}

class Track {
public:
    Track(const AVFormatContext* input, const int index)
        : in_(input->streams[index])
        , decoder_(openDecoder(in_))
    {
    }
    virtual ~Track() = default;
    Track(const Track&) = delete;
    Track& operator=(const Track&) = delete;

    int index() const { return in_->index; }
    bool done() const { return done_; }

    // origin and cut are in the stream's own time base.
    void take(const AVPacket* packet, Writer& writer, const std::int64_t origin, const std::optional<std::int64_t> cut)
    {
        check(avcodec_send_packet(decoder_.get(), packet), "decoding");
        while (!done_) {
            const int result = avcodec_receive_frame(decoder_.get(), frame_.get());
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) {
                return;
            }
            check(result, "decoding");
            use(writer, origin, cut);
            av_frame_unref(frame_.get());
        }
    }

    void finish(Writer& writer, const std::int64_t origin, const std::optional<std::int64_t> cut)
    {
        if (!done_) {
            take(nullptr, writer, origin, cut);
        }
        flush(writer);
        writer.drain(encoder_.get(), out_, nullptr);
    }

protected:
    virtual void use(Writer& writer, std::int64_t origin, std::optional<std::int64_t> cut) = 0;
    virtual void flush(Writer&) {}

    std::int64_t stamp(const std::int64_t origin, const std::int64_t previous) const
    {
        return frame_->best_effort_timestamp == AV_NOPTS_VALUE ? previous + 1
                                                               : frame_->best_effort_timestamp - origin;
    }

    AVStream* in_;
    Codec decoder_;
    Codec encoder_;
    AVStream* out_ = nullptr;
    Frame frame_{made(av_frame_alloc(), "frame")};
    bool done_ = false;
};

class VideoTrack final : public Track {
public:
    VideoTrack(const AVFormatContext* input, const int index, Writer& writer)
        : Track(input, index)
    {
        const AVCodec* const codec = encoderNamed(kVideoEncoder);
        encoder_.reset(made(avcodec_alloc_context3(codec), "video encoder"));
        const int shortSide = std::min(decoder_->width, decoder_->height);
        const double scale = shortSide > kMaxShortSide ? static_cast<double>(kMaxShortSide) / shortSide : 1.0;
        encoder_->width = even(static_cast<int>(decoder_->width * scale));
        encoder_->height = even(static_cast<int>(decoder_->height * scale));
        encoder_->pix_fmt = softwareFormatOf(encoder_.get(), codec);
        encoder_->sample_aspect_ratio = decoder_->sample_aspect_ratio;
        encoder_->time_base = in_->time_base;
        const AVRational rate = av_guess_frame_rate(const_cast<AVFormatContext*>(input), in_, nullptr);
        encoder_->framerate = rate;
        encoder_->gop_size = rate.den > 0 ? kKeySeconds * rate.num / rate.den : 0;
        encoder_->bit_rate = kVideoBitRate;
        encoder_->rc_max_rate = kVideoBitRate;
        encoder_->rc_buffer_size = static_cast<int>(kBufferSeconds * kVideoBitRate);
        markGlobalHeader(encoder_.get(), writer);
        AVDictionary* options = nullptr;
        for (const auto& [key, value] : kVideoOptions) {
            check(av_dict_set(&options, key, value, 0), "encoder options");
        }
        const int opened = avcodec_open2(encoder_.get(), codec, &options);
        const Dictionary left(options);
        check(opened, "the video encoder cannot start");
        if (av_dict_count(left.get()) != 0) {
            throw std::runtime_error(
                std::string("the video encoder took no option ") + av_dict_iterate(left.get(), nullptr)->key);
        }
        out_ = writer.addStream(encoder_.get());
        const AVPacketSideData* const turn = av_packet_side_data_get(
            in_->codecpar->coded_side_data, in_->codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);
        if (turn != nullptr) {
            AVPacketSideData* const copy = made(av_packet_side_data_new(&out_->codecpar->coded_side_data,
                                                    &out_->codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX,
                                                    turn->size, 0),
                "rotation");
            std::memcpy(copy->data, turn->data, turn->size);
        }
        scaled_->format = encoder_->pix_fmt;
        scaled_->width = encoder_->width;
        scaled_->height = encoder_->height;
        check(av_frame_get_buffer(scaled_.get(), 0), "video frame");
    }

    std::int64_t reached() const { return last_; }
    AVRational timeBase() const { return in_->time_base; }

private:
    void use(Writer& writer, const std::int64_t origin, const std::optional<std::int64_t> cut) override
    {
        const std::int64_t at = stamp(origin, last_);
        if (cut.has_value() && at >= *cut) {
            done_ = true;
            return;
        }
        if (at <= last_) {
            return;
        }
        last_ = at;
        scale_.reset(sws_getCachedContext(scale_.release(), frame_->width, frame_->height,
            static_cast<AVPixelFormat>(frame_->format), encoder_->width, encoder_->height, encoder_->pix_fmt,
            SWS_BICUBIC, nullptr, nullptr, nullptr));
        if (!scale_) {
            throw std::runtime_error("the video frames cannot be scaled");
        }
        check(av_frame_make_writable(scaled_.get()), "video frame");
        check(sws_scale_frame(scale_.get(), scaled_.get(), frame_.get()), "scaling");
        scaled_->pts = at;
        writer.drain(encoder_.get(), out_, scaled_.get());
    }

    Frame scaled_{made(av_frame_alloc(), "video frame")};
    Scale scale_;
    std::int64_t last_ = -1;
};

int sampleRateFor(const AVCodecContext* context, const AVCodec* codec, const int wanted)
{
    const void* rates = nullptr;
    int count = 0;
    check(avcodec_get_supported_config(context, codec, AV_CODEC_CONFIG_SAMPLE_RATE, 0, &rates, &count),
        "encoder rates");
    const auto* const list = static_cast<const int*>(rates);
    if (list == nullptr || std::find(list, list + count, wanted) != list + count) {
        return wanted;
    }
    return kCommonSampleRate;
}

AVSampleFormat sampleFormatFor(const AVCodecContext* context, const AVCodec* codec)
{
    const void* formats = nullptr;
    int count = 0;
    check(avcodec_get_supported_config(context, codec, AV_CODEC_CONFIG_SAMPLE_FORMAT, 0, &formats, &count),
        "encoder sample formats");
    if (formats == nullptr || count == 0) {
        throw std::runtime_error("the audio encoder names no sample format");
    }
    return static_cast<const AVSampleFormat*>(formats)[0];
}

class AudioTrack final : public Track {
public:
    AudioTrack(const AVFormatContext* input, const int index, Writer& writer)
        : Track(input, index)
    {
        const AVCodec* const codec = encoderNamed(kAudioEncoder);
        encoder_.reset(made(avcodec_alloc_context3(codec), "audio encoder"));
        encoder_->sample_rate = sampleRateFor(encoder_.get(), codec, decoder_->sample_rate);
        encoder_->sample_fmt = sampleFormatFor(encoder_.get(), codec);
        av_channel_layout_default(&encoder_->ch_layout, std::min(decoder_->ch_layout.nb_channels, kMaxChannels));
        encoder_->bit_rate = kAudioBitRate;
        encoder_->time_base = AVRational{1, encoder_->sample_rate};
        markGlobalHeader(encoder_.get(), writer);
        check(avcodec_open2(encoder_.get(), codec, nullptr), "the audio encoder cannot start");
        out_ = writer.addStream(encoder_.get());
        SwrContext* resample = nullptr;
        check(swr_alloc_set_opts2(&resample, &encoder_->ch_layout, encoder_->sample_fmt, encoder_->sample_rate,
                  &decoder_->ch_layout, decoder_->sample_fmt, decoder_->sample_rate, 0, nullptr),
            "resampling");
        resample_.reset(resample);
        check(swr_init(resample_.get()), "resampling");
        fifo_.reset(made(av_audio_fifo_alloc(encoder_->sample_fmt, encoder_->ch_layout.nb_channels,
                             std::max(1, encoder_->frame_size)),
            "audio queue"));
        chunk_->format = encoder_->sample_fmt;
        check(av_channel_layout_copy(&chunk_->ch_layout, &encoder_->ch_layout), "audio frame");
        chunk_->sample_rate = encoder_->sample_rate;
        chunk_->nb_samples = chunkSamples();
        check(av_frame_get_buffer(chunk_.get(), 0), "audio frame");
    }

private:
    int chunkSamples() const { return encoder_->frame_size > 0 ? encoder_->frame_size : kLooseChunkSamples; }

    void use(Writer& writer, const std::int64_t origin, const std::optional<std::int64_t> cut) override
    {
        if (stamp(origin, 0) < 0) {
            return;
        }
        if (!next_.has_value()) {
            next_ = std::max<std::int64_t>(0,
                av_rescale_q(stamp(origin, 0), in_->time_base, encoder_->time_base));
        }
        if (cut.has_value() && !cutSamples_.has_value()) {
            cutSamples_ = av_rescale_q(*cut, in_->time_base, encoder_->time_base);
        }
        resampleInto(frame_->extended_data, frame_->nb_samples);
        pump(writer, false);
    }

    void flush(Writer& writer) override
    {
        if (!done_) {
            resampleInto(nullptr, 0);
            pump(writer, true);
        }
    }

    void resampleInto(const std::uint8_t* const* data, const int samples)
    {
        const int room = swr_get_out_samples(resample_.get(), samples);
        check(room, "resampling");
        if (room == 0) {
            return;
        }
        const Frame converted(made(av_frame_alloc(), "audio frame"));
        converted->format = encoder_->sample_fmt;
        check(av_channel_layout_copy(&converted->ch_layout, &encoder_->ch_layout), "audio frame");
        converted->sample_rate = encoder_->sample_rate;
        converted->nb_samples = room;
        check(av_frame_get_buffer(converted.get(), 0), "audio frame");
        const int produced = swr_convert(resample_.get(), converted->extended_data, room, data, samples);
        check(produced, "resampling");
        check(av_audio_fifo_write(fifo_.get(), reinterpret_cast<void**>(converted->extended_data), produced),
            "audio queue");
    }

    void pump(Writer& writer, const bool last)
    {
        const int size = chunkSamples();
        while (!done_ && (av_audio_fifo_size(fifo_.get()) >= size || (last && av_audio_fifo_size(fifo_.get()) > 0))) {
            if (cutSamples_.has_value() && next_.value_or(0) >= *cutSamples_) {
                done_ = true;
                return;
            }
            chunk_->nb_samples = size;
            check(av_frame_make_writable(chunk_.get()), "audio frame");
            const int read = av_audio_fifo_read(fifo_.get(), reinterpret_cast<void**>(chunk_->data),
                std::min(size, av_audio_fifo_size(fifo_.get())));
            check(read, "audio queue");
            chunk_->nb_samples = read;
            chunk_->pts = next_.value_or(0);
            next_ = chunk_->pts + read;
            writer.drain(encoder_.get(), out_, chunk_.get());
        }
    }

    Resample resample_;
    Fifo fifo_;
    Frame chunk_{made(av_frame_alloc(), "audio frame")};
    std::optional<std::int64_t> next_;
    std::optional<std::int64_t> cutSamples_;
};

}  // namespace

VideoFacts probeVideo(const QString& location)
{
    const Input input(location);
    return {input.bytes(), lengthOf(input.format())};
}

bool needsConversion(const VideoFacts& facts)
{
    return facts.bytes > static_cast<std::int64_t>(kMaxStoryVideoBytes) || !facts.length.has_value()
        || *facts.length > std::chrono::seconds(kMaxStoryVideoSeconds);
}

bool needsConversion(const VideoFacts& facts, const VideoSpan& span)
{
    return needsConversion(facts) || span.from.count() > 0
        || (span.length.has_value() && *facts.length > *span.length);
}

bool convertVideo(const QString& from, const QString& to, const VideoSpan& span, const ConversionProgress& progress)
{
    const Input input(from);
    AVFormatContext* const in = input.format();
    const int videoIndex = av_find_best_stream(in, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    check(videoIndex, "the file has no video");
    const int audioIndex = av_find_best_stream(in, AVMEDIA_TYPE_AUDIO, -1, videoIndex, nullptr, 0);
    Writer writer(to);
    VideoTrack video(in, videoIndex, writer);
    std::optional<AudioTrack> audio;
    if (audioIndex >= 0) {
        audio.emplace(in, audioIndex, writer);
    }
    writer.start();

    const std::int64_t start = (in->start_time == AV_NOPTS_VALUE ? 0 : in->start_time)
        + av_rescale_q(span.from.count(), kMillisecond, AV_TIME_BASE_Q);
    if (span.from.count() > 0) {
        check(avformat_seek_file(in, -1, std::numeric_limits<std::int64_t>::min(), start, start, 0), "seeking");
    }
    const auto originOf = [&](const AVStream* stream) { return av_rescale_q(start, AV_TIME_BASE_Q, stream->time_base); };
    const auto cutOf = [&](const AVStream* stream) -> std::optional<std::int64_t> {
        if (!span.length.has_value()) {
            return std::nullopt;
        }
        return av_rescale_q(span.length->count(), kMillisecond, stream->time_base);
    };
    const AVStream* const videoStream = in->streams[videoIndex];
    const AVStream* const audioStream = audio.has_value() ? in->streams[audioIndex] : nullptr;
    std::optional<std::chrono::milliseconds> whole = lengthOf(in);
    if (whole.has_value()) {
        whole = std::max(std::chrono::milliseconds(0), *whole - span.from);
    }
    if (span.length.has_value()) {
        whole = whole.has_value() ? std::min(*whole, *span.length) : span.length;
    }

    const Packet packet(made(av_packet_alloc(), "packet"));
    double told = 0;
    while (!video.done() || (audio.has_value() && !audio->done())) {
        const int read = av_read_frame(in, packet.get());
        if (read == AVERROR_EOF) {
            break;
        }
        check(read, "reading the video");
        if (packet->stream_index == videoIndex && !video.done()) {
            video.take(packet.get(), writer, originOf(videoStream), cutOf(videoStream));
        } else if (audioStream != nullptr && packet->stream_index == audioIndex && !audio->done()) {
            audio->take(packet.get(), writer, originOf(audioStream), cutOf(audioStream));
        }
        av_packet_unref(packet.get());
        if (whole.has_value() && whole->count() > 0) {
            const double fraction = std::clamp(
                static_cast<double>(av_rescale_q(video.reached(), videoStream->time_base, kMillisecond))
                    / static_cast<double>(whole->count()),
                0.0, 1.0);
            if (fraction - told >= kProgressStep) {
                told = fraction;
                if (!progress(fraction)) {
                    return false;
                }
            }
        }
    }
    video.finish(writer, originOf(videoStream), cutOf(videoStream));
    if (audio.has_value()) {
        audio->finish(writer, originOf(audioStream), cutOf(audioStream));
    }
    writer.finish();
    return progress(1.0);
}

}  // namespace bazarish::app
