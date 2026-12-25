#include "SettingsModal.h"

#include "AppPaths.h"
#include "ui/edit/LicenseModal.h"
#include "ui/parts/ValueText.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Style.h"

#include <tuple>

namespace ar
{
    namespace
    {
        constexpr int noDeviceId = 1;   // deviceBox 의 "(none)" 항목 id
        constexpr int labelWidth = 110;   // 항목 이름표 폭 (가장 긴 "Output channel" 18 r 이 97 + Label 안 여백 10)
    }

    SettingsModal::SettingsModal (DeviceManager& dm) : deviceManager (dm)
    {
        for (auto* l : { &typeLabel, &deviceLabel, &outputDeviceLabel, &inputChannelLabel, &outputChannelLabel, &rateLabel, &bufferLabel })
        {
            l->setJustificationType (juce::Justification::centredRight);
            l->setFont (juce::FontOptions (style::modalLabelSize));
            addAndMakeVisible (l);
        }

        addAndMakeVisible (typeBox);
        addAndMakeVisible (deviceBox);
        addAndMakeVisible (outputDeviceBox);

        addAndMakeVisible (inputChannelBox);
        addAndMakeVisible (outputChannelBox);
        addAndMakeVisible (rateBox);
        addAndMakeVisible (bufferBox);

        typeBox.onChange = [this]
        {
            refreshInputDevices();
            refreshOutputDevices();
            refreshFormatOptions();
        };
        outputDeviceBox.onChange = [this] { refreshFormatOptions(); };
        deviceBox.onChange = [this]
        {
            // 입출력이 한 장치인 드라이버(ASIO 등)는 출력 장치가 입력 장치를 따라간다
            if (auto* type = selectedType(); type != nullptr && ! type->hasSeparateInputsAndOutputs())
                refreshOutputDevices();
            refreshFormatOptions();
        };

        saveSettingsButton.onClick   = [this] { save(); };
        cancelButton.onClick = [this] { close (false); };
        addAndMakeVisible (saveSettingsButton);
        addAndMakeVisible (cancelButton);

        openSourceButton.onClick = [this] { LicenseModal::show (this); };
        addAndMakeVisible (openSourceButton);

        refreshDeviceTypes();
        refreshFormatOptions();
        setSize (572, 260);   // 16 + 장치 줄 3개·채널 줄 1개·샘플레이트/버퍼 줄 1개 (28 + 8) + 여백 20 + 버튼 28 + 16
    }

    void SettingsModal::show (DeviceManager& dm,
                               juce::Component* parent,
                               std::function<void (bool)> onClosed)
    {
        auto content = std::make_unique<SettingsModal> (dm);
        content->onClosed = std::move (onClosed);
        auto& cancelButton = content->cancelButton;

        ModalWindow::show ("Settings", std::move (content), parent, cancelButton);
    }

    //==============================================================================
    void SettingsModal::refreshDeviceTypes()
    {
        typeBox.clear (juce::dontSendNotification);

        const auto& types = deviceManager.getAvailableDeviceTypes();
        const auto current = deviceManager.getCurrentAudioDeviceType();

        for (int i = 0; i < types.size(); ++i)
        {
            typeBox.addItem (types[i]->getTypeName(), i + 1);

            if (types[i]->getTypeName() == current)
                typeBox.setSelectedId (i + 1, juce::dontSendNotification);
        }

        if (typeBox.getSelectedId() == 0 && typeBox.getNumItems() > 0)
            typeBox.setSelectedItemIndex (0, juce::dontSendNotification);

        refreshInputDevices();
        refreshOutputDevices();
    }

    juce::AudioIODeviceType* SettingsModal::selectedType() const
    {
        const auto& types = deviceManager.getAvailableDeviceTypes();
        const int index = typeBox.getSelectedId() - 1;
        return juce::isPositiveAndBelow (index, types.size()) ? types[index] : nullptr;
    }

    void SettingsModal::refreshInputDevices()
    {
        deviceBox.clear (juce::dontSendNotification);
        deviceBox.addItem ("(none)", noDeviceId);

        if (auto* type = selectedType())
        {
            type->scanForDevices();
            const auto names = type->getDeviceNames (true);

            const auto setup = deviceManager.getAudioDeviceSetup();
            const bool isCurrentType = type->getTypeName() == deviceManager.getCurrentAudioDeviceType();

            for (int i = 0; i < names.size(); ++i)
            {
                deviceBox.addItem (names[i], noDeviceId + 1 + i);

                if (isCurrentType && names[i] == setup.inputDeviceName)
                    deviceBox.setSelectedId (noDeviceId + 1 + i, juce::dontSendNotification);
            }

            if (isCurrentType && setup.inputDeviceName.isEmpty())
                deviceBox.setSelectedId (noDeviceId, juce::dontSendNotification);

            if (deviceBox.getSelectedId() == 0)
                deviceBox.setSelectedId (names.isEmpty() ? noDeviceId
                                                         : noDeviceId + 1 + type->getDefaultDeviceIndex (true),
                                         juce::dontSendNotification);
        }
    }

    void SettingsModal::refreshOutputDevices()
    {
        outputDeviceBox.clear (juce::dontSendNotification);

        auto* type = selectedType();

        if (type == nullptr)
        {
            outputDeviceBox.setEnabled (false);
            return;
        }

        if (! type->hasSeparateInputsAndOutputs())
        {
            // 입출력이 한 장치인 드라이버: 입력 장치를 그대로 보여주고 고를 수 없게 한다
            const auto inputName = selectedInputName();

            if (inputName.isNotEmpty())
            {
                outputDeviceBox.addItem (inputName, 1);
                outputDeviceBox.setSelectedId (1, juce::dontSendNotification);
            }

            outputDeviceBox.setEnabled (false);
            return;
        }

        // 장치 목록은 refreshInputDevices() 에서 이미 scanForDevices() 로 갱신됨
        const auto names = type->getDeviceNames (false);

        const auto setup = deviceManager.getAudioDeviceSetup();
        const bool isCurrentType = type->getTypeName() == deviceManager.getCurrentAudioDeviceType();

        // "(none)" 은 넣지 않는다: 출력이 없으면 소리가 안 나므로
        for (int i = 0; i < names.size(); ++i)
        {
            outputDeviceBox.addItem (names[i], i + 1);

            if (isCurrentType && names[i] == setup.outputDeviceName)
                outputDeviceBox.setSelectedId (i + 1, juce::dontSendNotification);
        }

        if (outputDeviceBox.getSelectedId() == 0 && ! names.isEmpty())
            outputDeviceBox.setSelectedId (juce::jmax (0, type->getDefaultDeviceIndex (false)) + 1,
                                           juce::dontSendNotification);

        outputDeviceBox.setEnabled (! names.isEmpty());
    }

    //==============================================================================
    juce::String SettingsModal::selectedInputName() const
    {
        return deviceBox.getSelectedId() > noDeviceId ? deviceBox.getText() : juce::String();
    }

    void SettingsModal::refreshFormatOptions()
    {
        auto* type = selectedType();
        const auto setup = deviceManager.getAudioDeviceSetup();
        const auto input = selectedInputName();
        const auto output = outputDeviceBox.getText();
        const bool current = type != nullptr && type->getTypeName() == deviceManager.getCurrentAudioDeviceType()
                          && input == setup.inputDeviceName && output == setup.outputDeviceName;
        auto* device = current ? deviceManager.getCurrentAudioDevice() : nullptr;
        std::unique_ptr<juce::AudioIODevice> preview;
        if (device == nullptr && type != nullptr && (input.isNotEmpty() || output.isNotEmpty()))
        {
            preview.reset (type->createDevice (output, input));
            if (preview != nullptr && preview->getLastError().isEmpty())
                device = preview.get();
        }

        // 채널: 지금 열려 있는 장치면 열린 채널을, 다른 장치를 골랐으면 기본값 (입력 1, 출력 1+2 / 출력이 하나뿐이면 1)
        const auto inputNames = device != nullptr ? device->getInputChannelNames() : juce::StringArray();
        const auto outputNames = device != nullptr ? device->getOutputChannelNames() : juce::StringArray();
        const bool isOpen = current && device != nullptr;
        const auto openOutputs = isOpen ? device->getActiveOutputChannels() : juce::BigInteger();
        const bool hasOpenOutput = openOutputs.findNextSetBit (0) >= 0;

        fillChannelList (inputChannelBox, inputNames, true, isOpen ? juce::jmax (0, deviceManager.inputChannelOf (*device)) : 0, false);
        fillChannelList (outputChannelBox, outputNames, false, juce::jmax (0, openOutputs.findNextSetBit (0)),
                         hasOpenOutput ? openOutputs.countNumberOfSetBits() >= 2 : outputNames.size() >= 2);

        sampleRates = device != nullptr ? device->getAvailableSampleRates() : juce::Array<double>();
        // JACK: 장치는 서버의 지금 크기 하나만 알려 주므로, 요청할 크기 목록을 우리가 준다 (DeviceManager::applyJackBuffer)
        const bool jack = type != nullptr && type->getTypeName() == DeviceManager::jackTypeName;
        bufferSizes = device == nullptr ? juce::Array<int>()
                    : jack ? juce::Array<int> (DeviceManager::jackBufferSizes.data(), (int) DeviceManager::jackBufferSizes.size())
                           : device->getAvailableBufferSizes();

        const auto fill = [] (juce::ComboBox& box, const auto& values, double preferred, auto format)
        {
            box.clear (juce::dontSendNotification);
            box.addItem ("Device default", 1);
            int selected = 1;
            for (int i = 0; i < values.size(); ++i)
            {
                box.addItem (format (values[i]), i + 2);
                if (std::abs (values[i] - preferred) < 0.5)
                    selected = i + 2;
            }
            box.setSelectedId (selected, juce::dontSendNotification);
            box.setEnabled (! values.isEmpty());
        };

        fill (rateBox, sampleRates, current ? setup.sampleRate : 0.0,
              [] (double hz) { return juce::String (juce::roundToInt (hz)); });
        fill (bufferBox, bufferSizes, jack ? deviceManager.getJackBuffer() : current ? setup.bufferSize : 0,
              [] (int samples) { return juce::String (samples); });
    }

    void SettingsModal::save()
    {
        auto* type = selectedType();

        if (type == nullptr)
        {
            close (false);
            return;
        }

        const auto previousType = deviceManager.getCurrentAudioDeviceType();
        const auto previousSetup = deviceManager.getAudioDeviceSetup();
        const int previousInput = deviceManager.getInputChannel();
        const int previousJackBuffer = deviceManager.getJackBuffer();
        const bool hadDevice = deviceManager.getCurrentAudioDevice() != nullptr;
        if (previousType != type->getTypeName())
            deviceManager.setCurrentAudioDeviceType (type->getTypeName(), true);

        auto setup = deviceManager.getAudioDeviceSetup();
        const auto inputName = selectedInputName();

        setup.inputDeviceName = inputName;

        const auto outputName = outputDeviceBox.getText();   // 비활성/빈 경우 빈 문자열
        setup.outputDeviceName = outputName;

        if (! type->hasSeparateInputsAndOutputs() && inputName.isNotEmpty())
            setup.outputDeviceName = inputName;   // ASIO 처럼 입출력이 한 장치인 드라이버: 입력 장치가 우선

        setup.sampleRate = rateBox.getSelectedId() > 1 ? sampleRates[rateBox.getSelectedId() - 2] : 0.0;
        setup.bufferSize = bufferBox.getSelectedId() > 1 ? bufferSizes[bufferBox.getSelectedId() - 2] : 0;

        // 고른 채널만 연다. 고른 것이 없으면 (장치에 채널이 없거나 목록에 없는 채널) JUCE 기본 채널
        const auto inputChannel = chosenChannel (inputChannelBox);
        const auto outputChannel = chosenChannel (outputChannelBox);
        setup.useDefaultInputChannels = ! inputChannel.has_value();
        setup.useDefaultOutputChannels = ! outputChannel.has_value();

        if (inputChannel.has_value())
        {
            setup.inputChannels.clear();
            setup.inputChannels.setBit (inputChannel->first);
        }

        // 장치가 다시 시작될 때 DeviceBridge 가 읽으므로 장치를 열기 전에
        deviceManager.setChosenInputChannel (inputChannel.has_value() ? inputChannel->first : -1);

        // JACK 버퍼는 클라이언트를 열 때만 요청되므로 장치를 닫아 새로 만들게 한다
        if (type->getTypeName() == DeviceManager::jackTypeName)
        {
            deviceManager.setJackBuffer (setup.bufferSize);
            deviceManager.closeAudioDevice();
        }
        deviceManager.applyJackBuffer (type->getTypeName());

        if (outputChannel.has_value())
        {
            setup.outputChannels.clear();
            setup.outputChannels.setRange (outputChannel->first, outputChannel->second ? 2 : 1, true);
        }

        const auto error = deviceManager.setAudioDeviceSetup (setup, true);

        if (error.isNotEmpty())
        {
            // 실패하면 창을 닫지 않고 다시 고르게 한다
            if (deviceManager.getCurrentAudioDeviceType() != previousType)
                deviceManager.setCurrentAudioDeviceType (previousType, true);

            auto message = error;
            deviceManager.setChosenInputChannel (previousInput);
            deviceManager.setJackBuffer (previousJackBuffer);
            deviceManager.applyJackBuffer (previousType);
            if (hadDevice)
            {
                const auto restoreError = deviceManager.setAudioDeviceSetup (previousSetup, true);
                if (restoreError.isNotEmpty())
                    message += "\nCould not restore previous settings: " + restoreError;
            }
            else
                deviceManager.closeAudioDevice();

            showAlert (*this, "Could not open audio device", message, { { "OK", 0 } });
            return;
        }

        // 장치는 이미 바뀌었으므로 쓰기에 실패해도 창은 닫고 경고만 (설정창은 메인 창 가운데라 경고도 같은 자리)
        const auto file = paths::deviceSettingsFile();
        const bool written = deviceManager.saveState (file);

        close (true);
        reportWriteResult (*this, written, file);
    }

    void SettingsModal::close (bool saved)
    {
        auto callback = onClosed;

        ModalWindow::close (*this, saved ? 1 : 0);   // 창은 이후 스스로 삭제됨

        if (callback)
            callback (saved);
    }

    //==============================================================================
    void SettingsModal::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    }

    void SettingsModal::resized()
    {
        auto area = getLocalBounds().reduced (16);

        auto row = [&area] { auto r = area.removeFromTop (28); area.removeFromTop (8); return r; };

        for (auto [label, box] : { std::pair { &typeLabel, &typeBox },
                                   std::pair { &deviceLabel, &deviceBox },
                                   std::pair { &outputDeviceLabel, &outputDeviceBox } })
        {
            auto r = row();
            label->setBounds (r.removeFromLeft (labelWidth));
            r.removeFromLeft (8);
            box->setBounds (r);
        }

        // 한 줄에 둘: [이름표] 8 [콤보] 8 [이름표] 8 [콤보]. 채널 줄과 샘플레이트 / 버퍼 줄이 같은 자리
        for (auto [leftLabel, leftBox, rightLabel, rightBox] :
                 { std::tuple { &inputChannelLabel, &inputChannelBox, &outputChannelLabel, &outputChannelBox },
                   std::tuple { &rateLabel, &rateBox, &bufferLabel, &bufferBox } })
        {
            auto r = row();
            leftLabel->setBounds (r.removeFromLeft (labelWidth));
            r.removeFromLeft (8);
            const int boxWidth = (r.getWidth() - labelWidth - 8 * 2) / 2;   // 둘째 이름표 + 간격 8 두 번을 빼고 두 콤보가 나눠 가짐
            leftBox->setBounds (r.removeFromLeft (boxWidth));
            r.removeFromLeft (8);
            rightLabel->setBounds (r.removeFromLeft (labelWidth));
            r.removeFromLeft (8);
            rightBox->setBounds (r);
        }

        auto buttons = area.removeFromBottom (28);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        saveSettingsButton.setBounds (buttons.removeFromRight (90));
        openSourceButton.setBounds (buttons.removeFromLeft (110));   // 왼쪽 끝
    }
}
