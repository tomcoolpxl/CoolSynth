#pragma once

#include <utility>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

/*
    Audio devices made up for the tests, so no real one is opened: a device type with the devices it is given, each with
    its outputs. As JUCE's own devices do, one leaves out a channel it does not have and hands its callback only the
    outputs that are on, packed together (playBlock).
*/
namespace coolsynth::tests
{
    struct StandInDevice final : juce::AudioIODevice
    {
        StandInDevice(const juce::String& type, bool opens, const juce::String& name = "Speakers", juce::StringArray outputNames = { "Left", "Right" })
            : juce::AudioIODevice(name, type), works(opens), outputs(std::move(outputNames)) {}
        juce::StringArray getOutputChannelNames() override { return outputs; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 64, 128, 256, 441, 512 }; }
        int getDefaultBufferSize() override { return 441; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger& wanted, double rate, int size) override
        {
            if (! works)
                return "this mode does not open here";
            opened = true;
            if (opens != nullptr)
                ++*opens;
            active = wanted;
            active.setRange(mute ? 0 : outputs.size(), 1024, false);
            sampleRate = rate > 0.0 ? rate : 48000.0;
            bufferSize = size > 0 ? size : 441;
            return {};
        }
        void close() override { opened = false; }
        bool isOpen() override { return opened; }
        void start(juce::AudioIODeviceCallback* newCallback) override
        {
            callback = newCallback;
            if (callback != nullptr)
                callback->audioDeviceAboutToStart(this);
        }
        void stop() override
        {
            if (auto* last = std::exchange(callback, nullptr))
                last->audioDeviceStopped();
        }
        bool isPlaying() override { return opened; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return bufferSize; }
        double getCurrentSampleRate() override { return sampleRate; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return active; }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }

        /** One block asked of the callback: what each of the device's outputs then plays, by its own number. */
        juce::AudioBuffer<float> playBlock()
        {
            juce::AudioBuffer<float> all(outputs.size(), bufferSize);
            all.clear();
            std::vector<float*> on;
            for (int i = 0; i < outputs.size(); ++i)
                if (active[i])
                    on.push_back(all.getWritePointer(i));
            if (callback != nullptr)
                callback->audioDeviceIOCallbackWithContext(nullptr, 0, on.data(), static_cast<int>(on.size()), bufferSize, {});
            return all;
        }

        bool works;
        juce::StringArray outputs;
        juce::AudioIODeviceCallback* callback = nullptr;
        bool opened = false;
        bool mute = false;    // gives no output whatever is asked
        int* opens = nullptr; // its type's count
        juce::BigInteger active;
        double sampleRate = 48000.0;
        int bufferSize = 441;
    };

    struct StandInType final : juce::AudioIODeviceType
    {
        struct Made
        {
            juce::String name;
            juce::StringArray outputs;
        };

        StandInType(const juce::String& name, bool opens, std::vector<Made> made = { { "Speakers", { "Left", "Right" } } })
            : juce::AudioIODeviceType(name), works(opens), devices(std::move(made)) {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames(bool wantInputNames) const override
        {
            juce::StringArray names;
            if (! wantInputNames)
                for (const auto& d : devices)
                    names.add(d.name);
            return names;
        }
        int getDefaultDeviceIndex(bool) const override { return 0; }
        int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override
        {
            return device != nullptr && ! asInput ? getDeviceNames(false).indexOf(device->getName()) : -1;
        }
        bool hasSeparateInputsAndOutputs() const override { return true; }
        juce::AudioIODevice* createDevice(const juce::String& output, const juce::String&) override
        {
            for (const auto& d : devices)
                if (d.name == output)
                {
                    auto device = std::make_unique<StandInDevice>(getTypeName(), works, d.name, d.outputs);
                    device->mute = mute;
                    device->opens = &opens;
                    return device.release();
                }
            return nullptr;
        }
        /** As the system tells it when a device is plugged in or out. */
        void tellChanged() { callDeviceChangeListeners(); }

        bool works;
        std::vector<Made> devices;
        bool mute = false;
        int opens = 0;
    };

    /** "Output 1" to "Output <count>", as a Mac names an interface's outputs. */
    inline juce::StringArray numberedOutputs(int count)
    {
        juce::StringArray names;
        for (int i = 1; i <= count; ++i)
            names.add("Output " + juce::String(i));
        return names;
    }
}
