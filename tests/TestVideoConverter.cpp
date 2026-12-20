// Bazarish project (c) 2026
#include "TestUtil.hpp"
#include "VideoConverter.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/display.h>
}

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

using bazarish::app::VideoFacts;
using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr std::int64_t kMiB = 1024 * 1024;
constexpr milliseconds kSourceLength{4000};
constexpr milliseconds kCut{2000};
constexpr milliseconds kSkip{1500};
constexpr milliseconds kSlack{150};
constexpr int kScaledWidth = 1280;
constexpr int kScaledHeight = 720;
constexpr int kSourceRate = 44100;
constexpr int kStereo = 2;
constexpr double kQuarterTurn = 90.0;

struct Stream {
    AVCodecID codec = AV_CODEC_ID_NONE;
    int width = 0;
    int height = 0;
    int sampleRate = 0;
    int channels = 0;
    double rotation = 0;
};

struct Probe {
    milliseconds length{0};
    std::vector<Stream> streams;
};

Probe probe(const QString& path)
{
    AVFormatContext* format = nullptr;
    CHECK(avformat_open_input(&format, path.toUtf8().constData(), nullptr, nullptr) == 0);
    CHECK(avformat_find_stream_info(format, nullptr) >= 0);
    Probe out;
    out.length = milliseconds(av_rescale_q(format->duration, AV_TIME_BASE_Q, AVRational{1, 1000}));
    for (unsigned i = 0; i < format->nb_streams; ++i) {
        const AVCodecParameters* const parameters = format->streams[i]->codecpar;
        Stream stream{parameters->codec_id, parameters->width, parameters->height, parameters->sample_rate,
            parameters->ch_layout.nb_channels, 0};
        const AVPacketSideData* const turn = av_packet_side_data_get(
            parameters->coded_side_data, parameters->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);
        if (turn != nullptr) {
            stream.rotation = av_display_rotation_get(reinterpret_cast<const std::int32_t*>(turn->data));
        }
        out.streams.push_back(stream);
    }
    avformat_close_input(&format);
    return out;
}

bool near(const milliseconds value, const milliseconds expected)
{
    return std::abs((value - expected).count()) <= kSlack.count();
}

}  // namespace

int main(int argc, char** argv)
try {
    const QCoreApplication app(argc, argv);
    const QString source = QStringLiteral(BAZARISH_TEST_DATA) + QStringLiteral("/turned.mkv");

    const VideoFacts facts = bazarish::app::probeVideo(source);
    CHECK(facts.bytes == QFileInfo(source).size());
    CHECK(facts.length.has_value() && near(*facts.length, kSourceLength));
    CHECK(!bazarish::app::needsConversion(facts));
    CHECK(!bazarish::app::needsConversion({kMiB, seconds(60)}));
    CHECK(bazarish::app::needsConversion({kMiB, seconds(61)}));
    CHECK(bazarish::app::needsConversion({20 * kMiB + 1, seconds(1)}));
    CHECK(bazarish::app::needsConversion({kMiB, std::nullopt}));

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    CHECK(QFile::copy(source, dir.filePath(QStringLiteral("part.mkv"))));
    CHECK(QDir::setCurrent(dir.path()));
    const QString listed = dir.filePath(QStringLiteral("listed.mp4"));
    {
        QFile list(listed);
        CHECK(list.open(QIODevice::WriteOnly));
        const QByteArray text = "ffconcat version 1.0\nfile 'part.mkv'\n";
        CHECK(list.write(text) == text.size());
    }
    CHECK_THROWS(bazarish::app::probeVideo(listed));
    const QString cutPath = dir.filePath(QStringLiteral("cut.mp4"));
    std::vector<double> told;
    CHECK(bazarish::app::convertVideo(source, cutPath, {milliseconds(0), kCut}, [&](const double fraction) {
        told.push_back(fraction);
        return true;
    }));
    CHECK(!told.empty() && told.back() == 1.0);
    for (std::size_t i = 1; i < told.size(); ++i) {
        CHECK(told[i] >= told[i - 1]);
    }
    const Probe cut = probe(cutPath);
    CHECK(near(cut.length, kCut));
    CHECK(cut.streams.size() == 2);
    CHECK(cut.streams[0].codec == AV_CODEC_ID_H264);
    CHECK(cut.streams[0].width == kScaledWidth && cut.streams[0].height == kScaledHeight);
    CHECK(std::abs(std::abs(cut.streams[0].rotation) - kQuarterTurn) < 1);
    CHECK(cut.streams[1].codec == AV_CODEC_ID_AAC);
    CHECK(cut.streams[1].sampleRate == kSourceRate && cut.streams[1].channels == kStereo);

    const QString wholePath = dir.filePath(QStringLiteral("whole.mp4"));
    CHECK(bazarish::app::convertVideo(source, wholePath, {}, [](double) { return true; }));
    CHECK(near(probe(wholePath).length, kSourceLength));

    const QString middlePath = dir.filePath(QStringLiteral("middle.mp4"));
    CHECK(bazarish::app::convertVideo(source, middlePath, {kSkip, kCut}, [](double) { return true; }));
    CHECK(near(probe(middlePath).length, kCut));
    const QString tailPath = dir.filePath(QStringLiteral("tail.mp4"));
    CHECK(bazarish::app::convertVideo(source, tailPath, {kSkip, std::nullopt}, [](double) { return true; }));
    CHECK(near(probe(tailPath).length, kSourceLength - kSkip));
    CHECK(!bazarish::app::needsConversion({kMiB, seconds(4)}, {}));
    CHECK(bazarish::app::needsConversion({kMiB, seconds(4)}, {kSkip, std::nullopt}));
    CHECK(bazarish::app::needsConversion({kMiB, seconds(4)}, {milliseconds(0), kCut}));
    CHECK(!bazarish::app::needsConversion({kMiB, seconds(4)}, {milliseconds(0), seconds(60)}));

    CHECK(!bazarish::app::convertVideo(
        source, dir.filePath(QStringLiteral("stopped.mp4")), {}, [](double) { return false; }));

    std::fprintf(stderr, "TestVideoConverter passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
