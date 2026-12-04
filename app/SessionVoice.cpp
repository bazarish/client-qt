// Bazarish project (c) 2026
#include "SessionController.hpp"

#include "MediaKeys.hpp"
#include "SessionShared.hpp"

#include "Session.hpp"

#include <bazarish/Crypto.hpp>
#include <bazarish/Limits.hpp>
#include <bazarish/Descriptor.hpp>
#include <bazarish/Portal.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QByteArray>
#include <QGuiApplication>
#include <chrono>
#include <QTimer>
#include <cstring>

#include <algorithm>
#include <array>
#include <ctime>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace bazarish::app {

namespace {
constexpr qint64 kMaxVoiceMs = 2 * 60 * 1000;
constexpr qint64 kMinVoiceMs = 700;
constexpr int kVoiceTickMs = 50;
constexpr std::array<double, 3> kVoiceSpeeds = {1.0, 1.5, 2.0};
}  // namespace

VoiceNote& SessionController::voiceNote()
{
    if (!voice_) {
        voice_ = std::make_unique<VoiceNote>();
        connect(voice_.get(), &VoiceNote::playbackFinished, this, [this]() {
            const QString finished = voicePlaying_;
            voicePlaying_.clear();
            voiceTakePlaying_ = false;
            playbackTimer_.stop();
            voicePositionMs_ = 0;
            emit voiceChanged();
            // Behind another app or the lock screen the chat is not open, whatever is chosen in it.
            const Qt::ApplicationState shown = QGuiApplication::applicationState();
            if (finished.isEmpty() || activePeer_.isEmpty() || shown == Qt::ApplicationSuspended
                || shown == Qt::ApplicationHidden) {
                return;
            }
            const qint64 playedId = store_.messageByE2e(finished, activePeer_).id;
            if (playedId == 0) {
                return;
            }
            const StoredMessage next = store_.nextOfTypeAfter(activePeer_, playedId, client::kTypeAudio);
            if (!next.e2eId.isEmpty()) {
                playVoice(next.e2eId, 0);
            }
        });
        playbackTimer_.setInterval(kVoiceTickMs);
        connect(&playbackTimer_, &QTimer::timeout, this, [this]() {
            voicePositionMs_ = voice_->playbackPositionMs();
            emit voiceChanged();
        });
        voiceTimer_.setInterval(kVoiceTickMs);
        connect(&voiceTimer_, &QTimer::timeout, this, [this]() {
            voiceLevel_ = voice_->inputLevel();
            voiceElapsedMs_ = voice_->elapsedMs();
            emit voiceChanged();
            if (voiceElapsedMs_ >= kMaxVoiceMs
                || voice_->encodedBytes() >= bazarish::kMaxVoiceBytes) {
                stopVoiceRecording();
            }
        });
    }
    return *voice_;
}

void SessionController::startVoiceRecording()
{
    if (activePeer_.isEmpty() || voiceRecording_) {
        return;
    }
    discardVoiceTake();
    voiceError_.clear();
    try {
        voiceNote().startRecording();
    } catch (const std::exception& error) {
        voiceError_ = QString::fromUtf8(error.what());
        emit voiceChanged();
        return;
    }
    voiceRecording_ = true;
    voiceElapsedMs_ = 0;
    voiceLevel_ = 0.0;
    voiceTimer_.start();
    emit voiceChanged();
}

void SessionController::stopVoiceRecording()
{
    if (!voiceRecording_ || !voice_) {
        return;
    }
    voiceTimer_.stop();
    voiceRecording_ = false;
    voiceLevel_ = 0.0;
    const qint64 durationMs = voice_->elapsedMs();
    Bytes audio;
    try {
        audio = voice_->stopRecording();
    } catch (const std::exception& error) {
        voiceError_ = QString::fromUtf8(error.what());
        emit voiceChanged();
        return;
    }
    if (audio.empty() || durationMs < kMinVoiceMs) {
        voiceError_ = tr("Too short to send");
        emit voiceChanged();
        return;
    }
    voiceTake_ = toQByteArray(audio);
    voiceTakeMs_ = durationMs;
    voiceTakeWave_ = waveformHex(audio);
    emit voiceChanged();
}

void SessionController::playVoiceTake()
{
    if (voiceTake_.isEmpty()) {
        return;
    }
    if (voiceTakePlaying_) {
        stopVoiceTake();
        return;
    }
    stopVoice();
    voiceTakePlaying_ = true;
    emit voiceChanged();
    try {
        voiceNote().play(Bytes(voiceTake_.begin(), voiceTake_.end()));
        playbackTimer_.start();
    } catch (const std::exception& error) {
        voiceError_ = QString::fromUtf8(error.what());
        voiceTakePlaying_ = false;
        emit voiceChanged();
    }
}

void SessionController::stopVoiceTake()
{
    if (voice_) {
        voice_->stop();
    }
    playbackTimer_.stop();
    voiceTakePlaying_ = false;
    emit voiceChanged();
}

void SessionController::discardVoiceTake()
{
    if (voiceTakePlaying_) {
        stopVoiceTake();
    }
    voiceTake_.clear();
    voiceTakeMs_ = 0;
    voiceTakeWave_.clear();
    voiceError_.clear();
    emit voiceChanged();
}

void SessionController::sendVoiceTake()
{
    if (voiceTake_.isEmpty() || activePeer_.isEmpty()) {
        return;
    }
    unblockBeforeWriting(activePeer_);
    stopVoiceTake();
    const QByteArray audio = voiceTake_;
    const qint64 durationMs = voiceTakeMs_;
    const QString wave = voiceTakeWave_;
    discardVoiceTake();
    emit commands_.sendVoice(activePeer_, audio, durationMs, wave, takeReply(), newE2eId());
}

void SessionController::cancelVoiceRecording()
{
    if (voiceRecording_ && voice_) {
        voiceTimer_.stop();
        voiceRecording_ = false;
        voiceLevel_ = 0.0;
        voice_->cancelRecording();
    }
    discardVoiceTake();
}

qreal SessionController::voiceSpeed() const
{
    return kVoiceSpeeds.at(static_cast<std::size_t>(voiceSpeedStep_));
}

void SessionController::cycleVoiceSpeed()
{
    voiceSpeedStep_ = (voiceSpeedStep_ + 1) % static_cast<int>(kVoiceSpeeds.size());
    emit voiceChanged();
    if (!voicePlaying_.isEmpty()) {
        playVoice(voicePlaying_, voice_->playbackPositionMs());
    }
}

void SessionController::playVoice(const QString& e2eId, const qint64 fromMs)
{
    if (voicePlaying_ == e2eId && fromMs < 0) {
        stopVoice();
        return;
    }
    stopVoiceTake();
    stopTrack();
    voiceNote();
    voicePaused_ = false;
    if (voicePlaying_ != e2eId) {
        const StoredMessage note = store_.messageByE2e(e2eId, activePeer_);
        voicePlayingPeer_ = activePeer_;
        voicePlayingDurationMs_ = note.attDurationMs;
        voicePlayingWave_ = note.attWave;
    }
    voicePlaying_ = e2eId;
    voiceSeekMs_ = std::max<qint64>(0, fromMs);
    voicePositionMs_ = voiceSeekMs_;
    emit voiceChanged();
    // Read here, like a picture: a press on play must not wait for the worker.
    onVoiceLoaded(e2eId, store_.media(QString::fromLatin1(client::kVoiceKeyPrefix) + e2eId));
}

void SessionController::stopVoice()
{
    if (voice_) {
        voice_->stop();
    }
    playbackTimer_.stop();
    voicePositionMs_ = 0;
    voicePlaying_.clear();
    voicePaused_ = false;
    emit voiceChanged();
}

void SessionController::toggleVoicePause()
{
    if (voicePlaying_.isEmpty()) {
        return;
    }
    if (voicePaused_) {
        playVoice(voicePlaying_, voicePositionMs_);
        return;
    }
    voicePositionMs_ = voice_->playbackPositionMs();
    voice_->stop();
    playbackTimer_.stop();
    voicePaused_ = true;
    emit voiceChanged();
}

void SessionController::openPlayingVoice()
{
    const qint64 localId = store_.messageByE2e(voicePlaying_, voicePlayingPeer_).id;
    if (localId != 0) {
        openConversationAtMessage(voicePlayingPeer_, localId);
    }
}

void SessionController::onVoiceLoaded(const QString& e2eId, const QByteArray& bytes)
{
    if (voicePlaying_ != e2eId || !voice_) {
        return;
    }
    try {
        voice_->play(Bytes(bytes.begin(), bytes.end()), voiceSpeed(), voiceSeekMs_);
        playbackTimer_.start();
    } catch (const std::exception& error) {
        emit actionFailed(tr("This voice message is broken"));
        bazarish::log::warn("voice audio did not unpack: {}", error.what());
        voicePlaying_.clear();
        emit voiceChanged();
    }
}

}  // namespace bazarish::app
