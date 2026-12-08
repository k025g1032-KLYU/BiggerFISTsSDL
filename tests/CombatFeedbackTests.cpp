#include "Platform/CombatFeedback.h"
#include "Gameplay/Tutorial/TutorialIntroPresentation.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::puts("FAIL: expected sound asset directory and config path");
        return 1;
    }
    CombatFeedback feedback;
    CombatFeedbackConfig config;
    std::string error;
    const std::filesystem::path soundDirectory = argv[1];
    if (!LoadCombatFeedbackConfig(argv[2], config, error) ||
        !feedback.Initialize(soundDirectory, config, error, false) ||
        !feedback.HasAudioDevice()) {
        std::printf("FAIL: audio initialization: %s\n", error.c_str());
        return 1;
    }
    if (std::abs(config.bossModeChangeGain - 0.50f) > 0.001f ||
        std::abs(config.bossCrystalRiserGain - 0.55f) > 0.001f ||
        std::abs(config.bossSpreadBurstExplosionGain - 0.75f) > 0.001f ||
        std::abs(config.shieldedProjectileExplosionGain - 0.30f) > 0.001f ||
        std::abs(config.tutorialPersonnelGain - 0.95f) > 0.001f ||
        std::abs(config.tutorialVoiceMusicGain - 0.20f) > 0.001f ||
        std::abs(config.tutorialRadioBeepGain - 0.55f) > 0.001f) {
        std::puts("FAIL: original audio gains were not loaded");
        return 1;
    }
    feedback.PlayPunchHit();
    feedback.PlayRocketHit();
    feedback.PlayRocketLaunch();
    feedback.PlayUltimateLaunch();
    feedback.PlayDodge();
    feedback.PlaySystemRestart();
    feedback.PlayPunchSwing();
    feedback.PlayRocketReconnect();
    feedback.StopBattleAudio();
    const size_t initialVoiceCount = feedback.GetAllocatedBattleVoiceCount();
    for (int index = 0; index < 5; ++index)
        feedback.PlayPunchSwing();
    if (feedback.GetAllocatedBattleVoiceCount() < initialVoiceCount + 3) {
        std::puts("FAIL: simultaneous sounds replaced an active voice");
        return 1;
    }
    feedback.StopBattleAudio();
    if (feedback.GetQueuedBattleVoiceCount() != 0) {
        std::puts("FAIL: battle audio remained queued after stop");
        return 1;
    }
    // Combat previews only initialize the shared audio clips.
    feedback.PlayBattleEvent(BattleFeedbackEvent::BossTransmissionOpened);
    if (!feedback.IsTutorialRadioBeepPlaying()) {
        std::puts("FAIL: boss communications did not queue the shared radio beep");
        return 1;
    }
    feedback.StopBattleAudio();
    feedback.PlayBattleEvent(BattleFeedbackEvent::BossNeedleDashLaunched);
    if (feedback.IsTutorialRadioBeepPlaying() ||
        feedback.GetQueuedBattleVoiceCount() != 1) {
        std::puts("FAIL: Needle dash did not queue one attack launch sound");
        return 1;
    }
    feedback.StopBattleAudio();
    feedback.PlayBattleEvent(BattleFeedbackEvent::BossSpreadBurstExploded);
    feedback.PlayBattleEvent(BattleFeedbackEvent::ShieldedProjectileExploded);
    feedback.PlayBattleEvent(BattleFeedbackEvent::PunchImpact);
    feedback.PlayBattleEvent(BattleFeedbackEvent::RocketImpact);
    feedback.PlayPlayerHit(PlayerHitType::Projectile, false);
    feedback.PlayPlayerHit(PlayerHitType::Projectile, true);
    feedback.PlayPlayerHit(PlayerHitType::Projectile, false, true);
    feedback.PlayPlayerHit(PlayerHitType::ChargeUnit, false);
    feedback.PlayPlayerHit(PlayerHitType::NeedleFinisher, true);
    for (const auto& [name, cue] : config.cues) {
        if (name != "engineLoop") feedback.PlayCue(name);
    }
    feedback.SetEngineLoop(true);
    feedback.UpdateMusic(1.0f / 60.0f);
    if (!feedback.IsEngineLoopQueued()) {
        std::puts("FAIL: engine loop did not queue audio");
        return 1;
    }
    feedback.SetRocketLaunchGain(0.08f);
    feedback.StopBattleAudio();
    if (feedback.IsEngineLoopQueued()) {
        std::puts("FAIL: scene exit left engine audio queued");
        return 1;
    }
    feedback.SetRocketLaunchGain(config.rocketLaunchGain);
    feedback.SetEngineLoop(true);
    feedback.UpdateMusic(1.0f / 60.0f);
    feedback.SetEngineLoop(false);
    if (feedback.IsEngineLoopQueued()) {
        std::puts("FAIL: engine loop did not stop");
        return 1;
    }
    if (!feedback.InitializeFullGameAudio(soundDirectory, error)) {
        std::printf("FAIL: full game audio: %s\n", error.c_str());
        return 1;
    }
    SDL_AudioSpec beepSpec{};
    Uint8* beepData = nullptr;
    Uint32 beepBytes = 0;
    const std::string beepPath =
        (soundDirectory / "Tutorial" / "radio_beep.wav").string();
    if (!SDL_LoadWAV(beepPath.c_str(), &beepSpec, &beepData, &beepBytes)) {
        std::printf("FAIL: radio beep WAV: %s\n", SDL_GetError());
        return 1;
    }
    const double beepSeconds = static_cast<double>(beepBytes) /
        (SDL_AUDIO_FRAMESIZE(beepSpec) * beepSpec.freq);
    SDL_free(beepData);
    if (beepSeconds <= 32.0 / 60.0 ||
        beepSeconds > TutorialIntroPresentation::kRadioBeepTicks / 60.0) {
        std::puts("FAIL: radio beep duration does not fit the fixed 33 tick delay");
        return 1;
    }
    for (const auto& [name, ticks] : {
            std::pair{"connect_start.wav", TutorialIntroPresentation::kConnectVoiceTicks},
            std::pair{"base.wav", TutorialIntroPresentation::kBaseVoiceTicks},
            std::pair{"shield.wav", TutorialIntroPresentation::kShieldVoiceTicks},
            std::pair{"visual_link.wav", 372},
            std::pair{"mobility.wav", 375},
            std::pair{"punch.wav", 363},
            std::pair{"rocket_punch.wav", 425},
            std::pair{"defense.wav", 301},
            std::pair{"dodge.wav", 298},
            std::pair{"free_practice.wav", 864}}) {
        SDL_AudioSpec spec{};
        Uint8* data = nullptr;
        Uint32 bytes = 0;
        const std::string path =
            (soundDirectory / "Tutorial" / name).string();
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &bytes)) {
            std::printf("FAIL: tutorial WAV %s: %s\n", name, SDL_GetError());
            return 1;
        }
        const double seconds = static_cast<double>(bytes) /
            (SDL_AUDIO_FRAMESIZE(spec) * spec.freq);
        SDL_free(data);
        if (seconds > ticks / 60.0 || ticks / 60.0 - seconds > 0.1) {
            std::printf("FAIL: voice %s does not match %d fixed ticks\n",
                name, ticks);
            return 1;
        }
    }
    feedback.SetMusic("elevator");
    if (feedback.GetCurrentMusic() != "elevator" ||
        !feedback.IsMusicQueued("elevator")) {
        std::puts("FAIL: tutorial music did not start immediately");
        return 1;
    }
    feedback.UpdateMusic(1.0f / 60.0f);
    feedback.PlayTutorialRadioBeep();
    if (!feedback.IsTutorialRadioBeepPlaying() ||
        feedback.IsTutorialVoicePlaying()) {
        std::puts("FAIL: radio beep did not play separately from personnel voice");
        return 1;
    }
    feedback.PlayTutorialVoice("connect_start.wav");
    if (feedback.GetCurrentMusic() != "elevator" ||
        !feedback.IsTutorialVoicePlaying() ||
        feedback.IsTutorialRadioBeepPlaying()) {
        std::puts("FAIL: tutorial music or voice did not start");
        return 1;
    }
    feedback.PlayTutorialVoice("base.wav");
    feedback.PlayTutorialVoice("shield.wav");
    feedback.PlayTutorialVoice("free_practice.wav");
    feedback.PlayTutorialVoice("system/system_check_start.wav");
    if (!feedback.IsTutorialSystemVoicePlaying()) {
        std::puts("FAIL: explicit system check did not follow the briefing");
        return 1;
    }
    feedback.PlayTutorialRadioBeep();
    feedback.StopTutorialVoice();
    if (feedback.IsTutorialRadioBeepPlaying() ||
        feedback.IsTutorialVoicePlaying()) {
        std::puts("FAIL: leaving tutorial did not stop the radio beep");
        return 1;
    }
    feedback.SetMusic("boss");
    if (feedback.GetCurrentMusic() != "boss" ||
        !feedback.IsMusicQueued("boss") ||
        feedback.IsMusicQueued("elevator")) {
        std::puts("FAIL: battle music did not switch immediately");
        return 1;
    }
    feedback.UpdateMusic(1.0f / 60.0f);
    SDL_Delay(50);
    feedback.Shutdown();

    if (feedback.Initialize(soundDirectory / "missing", config, error, false) ||
        error.find("enemy_is_hit.wav") == std::string::npos) {
        std::puts("FAIL: missing WAV must report its filename");
        return 1;
    }
    if (LoadCombatFeedbackConfig(soundDirectory / "missing.cfg", config, error) ||
        error.find("missing.cfg") == std::string::npos) {
        std::puts("FAIL: missing config must report its filename");
        return 1;
    }
    const std::filesystem::path invalidConfig = std::filesystem::temp_directory_path() /
        ("BiggerFISTsSDL-feedback-" + std::to_string(SDL_GetTicksNS()) + ".cfg");
    {
        std::ofstream output(invalidConfig);
        output << "impactWav ../outside.wav\n";
    }
    const bool acceptedInvalidPath = LoadCombatFeedbackConfig(invalidConfig, config, error);
    std::filesystem::remove(invalidConfig);
    if (acceptedInvalidPath || error.find("line 1") == std::string::npos) {
        std::puts("FAIL: invalid WAV path must report its line");
        return 1;
    }
    {
        std::ofstream output(invalidConfig);
        output << "cue landing ../outside.wav 0.5\n";
    }
    const bool acceptedInvalidCue = LoadCombatFeedbackConfig(
        invalidConfig, config, error);
    std::filesystem::remove(invalidConfig);
    if (acceptedInvalidCue || error.find("line 1") == std::string::npos) {
        std::puts("FAIL: invalid cue must report its line");
        return 1;
    }
    {
        std::ofstream output(invalidConfig);
        output << "bossModeChangeGain -1\n";
    }
    const bool acceptedInvalidGain = LoadCombatFeedbackConfig(
        invalidConfig, config, error);
    std::filesystem::remove(invalidConfig);
    if (acceptedInvalidGain || error.find("line 1") == std::string::npos) {
        std::puts("FAIL: invalid gain must report its line");
        return 1;
    }
    std::puts("PASS: WAV loading, SDL audio playback and missing-file diagnostics");
    return 0;
}
