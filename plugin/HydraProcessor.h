#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <mutex>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "cc_map.h"
#include "emulator.h"

// The plugin: an emulated Hydrasynth Desktop (hydra::Emulator) as an instrument.
// MIDI goes to the instrument's MIDI input, the host parameters are its MIDI
// CCs (sent when the host or the editor changes them), and the 44.1 kHz output
// is resampled to the host rate. The plugin state holds the parameters and the
// instrument's flash (settings, banks); the firmware file is a global setting.
class HydraProcessor : public juce::AudioProcessor,
                       private juce::AudioProcessorParameter::Listener,
                       private juce::Timer {
public:
    HydraProcessor();
    ~HydraProcessor() override;

    // juce::AudioProcessor
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // For the editor.
    juce::File firmwareFile() const;
    void setFirmwareFile(const juce::File& file);
    juce::String statusText() const;
    // Latency: how far the emulator runs ahead of the host (a global setting).
    static constexpr std::array<int, 4> kLatencyFrames = {256, 512, 1024, 2048};  // at 44.1 kHz
    int latencyChoice() const;
    void setLatencyChoice(int choice);
    // Whether the editor shows the patch browser (a global setting).
    bool browserVisible() const;
    void setBrowserVisible(bool visible);
    juce::AudioParameterFloat& outputGain() { return *outputGain_; }
    // Sends the patches of a .hydra bank (or a single .patch) to a bank (0 = A
    // ... 4 = E) of the instrument over its MIDI input. Returns an error message,
    // or an empty string once the upload is under way (see statusText()).
    juce::String loadBank(const juce::File& file, int bank);
    // The instrument's patches and the current one (see Emulator::readPatches),
    // and selecting one by program change.
    bool readPatches(hydra::Emulator::Patches& out, std::uint64_t& generation) const;
    void selectPatch(int bank, int slot);
    // The emulated front panel (no-ops while no emulator runs).
    void panelInput(const hydra::Emulator::PanelInput& input);
    // The value (0..127) of the parameter for controller `cc` once the user, the host or the
    // instrument's panel has set it, else -1 (what the panel's knobs should show).
    int controllerValue(int cc) const {
        const int index = ccIndex_[static_cast<std::size_t>(cc) & 127];
        return index >= 0 && ccTouched_[static_cast<std::size_t>(index)] ? ccParameters_[static_cast<std::size_t>(index)]->get() : -1;
    }
    bool readPanel(hydra::FrontPanel::Lights& out, std::uint64_t& generation) const;

private:
    void parameterValueChanged(int index, float newValue) override;
    void parameterGestureChanged(int, bool) override {}
    // Moves the host parameters along with the instrument's panel (message thread).
    void timerCallback() override;

    // Starts (or restarts) the emulator with the current firmware and `flash`.
    void restartEmulator(std::vector<hydra::Machine::Config::FlashBlock> flash);
    // Remembers the running instrument's sound for the next restartEmulator (under lifeMutex_).
    void captureCurrentSound();
    void pullAudio(juce::AudioBuffer<float>& buffer, hydra::Emulator& emulator);
    // Emulator frames to keep buffered: the chosen latency, but at least a host
    // block plus some margin.
    std::size_t targetFill() const;
    void applyLatency();

    juce::ApplicationProperties settings_;

    std::array<juce::AudioParameterInt*, ccmap::kEntries.size()> ccParameters_{};
    std::array<std::atomic<bool>, ccmap::kEntries.size()> ccDirty_{};
    // Parameters changed by the user or the host (not just defaults): saved with the
    // project and sent again after the sound is restored.
    std::array<std::atomic<bool>, ccmap::kEntries.size()> ccTouched_{};
    // Controller changes from the instrument's panel: the latest value per parameter
    // (-1 none), handed from the audio thread to the timer.
    std::array<std::atomic<int>, ccmap::kEntries.size()> ccIncoming_{};
    std::array<std::int8_t, 128> ccIndex_{};
    std::array<juce::uint32, ccmap::kEntries.size()> gestureEnd_{};  // message thread; 0: no gesture
    std::atomic<int> applyingIndex_{-1};
    std::atomic<int> ccLoaded_{0}, ccSent_{0};  // for the status line
    std::vector<std::pair<std::uint8_t, std::uint8_t>> controllerScratch_;
    juce::AudioParameterFloat* outputGain_ = nullptr;
    std::atomic<bool> restoringState_{false};
    // The sound of a restored state (patch = bank * 128 + slot, -1 for none, and the
    // saved current patch with its unsaved edits), which the emulator restores once it
    // runs. Kept until it has, so that saving the project meanwhile does not lose it.
    // Under lifeMutex_.
    int pendingPatch_ = -1;
    std::vector<std::uint8_t> pendingEdit_;
    int lastPatch_ = -1;

    // The audio thread only try-locks emulatorLock_, which is held just for swapping
    // the emulator. Other threads (restart, state, status) serialise on lifeMutex_,
    // so they can wait for the emulator without stalling the audio thread.
    juce::SpinLock emulatorLock_;
    mutable std::recursive_mutex lifeMutex_;
    std::unique_ptr<hydra::Emulator> emulator_;
    std::vector<hydra::Machine::Config::FlashBlock> pendingFlash_;
    bool started_ = false;

    // Resampling from 44.1 kHz to the host rate.
    double ratio_ = 1.0;  // emulator samples per host sample
    int blockSize_ = 512;  // host samples
    std::array<juce::LagrangeInterpolator, 2> resamplers_;
    std::array<std::vector<float>, 2> fifo_;
    int fifoCount_ = 0;
    std::vector<float> scratchLeft_, scratchRight_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HydraProcessor)
};
