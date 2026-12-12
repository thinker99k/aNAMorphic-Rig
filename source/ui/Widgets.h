#pragma once

#include "engine/Block.h"
#include "NotoFontData.h"
#include "ui/Style.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ar
{
    // 마우스 규칙 (앱 전체): 조작은 왼쪽 클릭으로만 한다. 컨텍스트 메뉴는 없고 (모바일 대비, 할 일은 버튼으로),
    // 오른쪽/가운데/옆 버튼은 아무 동작도 하지 않는다. 클릭에 반응하는 컴포넌트는 LeftClickOnly<...> 로 선언하고,
    // 직접 mouseDown 을 처리하는 곳은 isLeftClick 으로 거른다
    inline bool isLeftClick (const juce::MouseEvent& e)
    {
        const auto buttons = e.mods.getRawFlags() & juce::ModifierKeys::allMouseButtonModifiers;
        return buttons == juce::ModifierKeys::leftButtonModifier && ! e.mods.isPopupMenu();   // macOS 의 Ctrl+클릭 = 오른쪽 클릭
    }

    // Base 의 마우스 동작을 왼쪽 클릭일 때만 부른다 (예: LeftClickOnly<juce::TextButton>)
    template <typename Base>
    struct LeftClickOnly : public Base
    {
        using Base::Base;

        void mouseDown (const juce::MouseEvent& e) override        { if (isLeftClick (e)) Base::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override          { if (isLeftClick (e)) Base::mouseUp (e); }
        void mouseDrag (const juce::MouseEvent& e) override        { if (isLeftClick (e)) Base::mouseDrag (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (isLeftClick (e)) Base::mouseDoubleClick (e); }
    };

    // 마우스를 올리거나 누르는 동안에도 밝아지지 않는 버튼 (Live 와 연관되거나 Live 에서도 쓰는 버튼: Live, MUTE). AppLookAndFeel 이 본다
    inline void disableHoverHighlight (juce::Button& b) { b.getProperties().set ("noHover", true); }
    inline bool hoverHighlightDisabled (juce::Button& b) { return (bool) b.getProperties()["noHover"]; }

    // 장치 채널 번호 표시 (first 는 0부터, 화면은 1부터): 하나 = "3", 둘 = "1+2"
    inline juce::String channelText (int first, int count)
    {
        return count == 2 ? juce::String (first + 1) + "+" + juce::String (first + 2) : juce::String (first + 1);
    }

    // 아래 줄 14칸 격자 (EditFootBar, LiveFootBar, 파라미터 바의 리셋 폭이 같이 쓴다): 칸 사이 bottomBarGap (= 바깥 여백),
    // 칸 폭 = (area 폭 - 13 x 간격) / 14 (1024 창에서 약 66.7 px), 칸 높이 = area 높이. first 번 칸부터 count 칸을 덮는 사각형
    constexpr int bottomBarCells = 14, bottomBarGap = 6;

    inline juce::Rectangle<int> bottomBarCell (juce::Rectangle<int> area, int first, int count = 1)
    {
        const float cell = (float) (area.getWidth() - (bottomBarCells - 1) * bottomBarGap) / (float) bottomBarCells;
        const auto edge = [&] (int i) { return area.getX() + juce::roundToInt ((float) i * (cell + (float) bottomBarGap)); };
        const int left = edge (first);
        const int right = edge (first + count) - bottomBarGap;
        return { left, area.getY(), right - left, area.getHeight() };
    }

    // 파라미터 바의 묶음 구분선 |: cell 번 칸과 다음 칸 사이 틈 가운데, 위아래 cellSeparatorInset 만큼 띄운다
    // (Live 프리셋 번호 | 이름 구분선과 같은 색·여백)
    constexpr float cellSeparatorInset = 14.0f;

    inline void drawCellSeparator (juce::Graphics& g, juce::Rectangle<int> area, int cell)
    {
        const int x = (bottomBarCell (area, cell).getRight() + bottomBarCell (area, cell + 1).getX()) / 2;
        g.setColour (juce::Colour (0xff4c5860));
        g.drawVerticalLine (x, (float) area.getY() + cellSeparatorInset, (float) area.getBottom() - cellSeparatorInset);
    }

    // 입출력 채널 목록 (설정창)
    //  - 항목 id: 단일 채널 = 1 + 채널(0부터), 출력 스테레오 쌍 = channelPairIdBase + 첫 채널(0부터)
    //  - 입력은 단일 채널만. 출력은 엔진이 모노 결과를 열린 채널에 복사하므로 스테레오 쌍 먼저, 그다음 단일 채널
    //  - 장치에 없는 채널이면 아무것도 선택하지 않고 번호만 보인다
    constexpr int channelPairIdBase = 1000;

    inline void fillChannelList (juce::ComboBox& box, const juce::StringArray& names, bool isInput, int first, bool stereo)
    {
        box.clear (juce::dontSendNotification);

        if (! isInput)
            for (int i = 0; i + 1 < names.size(); i += 2)
                box.addItem (channelText (i, 2) + ": " + names[i] + " / " + names[i + 1], channelPairIdBase + i);

        for (int i = 0; i < names.size(); ++i)
            box.addItem (channelText (i, 1) + ": " + names[i], i + 1);

        const bool pair = ! isInput && stereo;
        const int selectedId = pair ? channelPairIdBase + first : first + 1;
        box.setTextWhenNothingSelected (channelText (first, pair ? 2 : 1));
        box.setSelectedId (box.indexOfItemId (selectedId) >= 0 ? selectedId : 0, juce::dontSendNotification);
        box.setEnabled (! names.isEmpty());
    }

    // 고른 항목의 (첫 채널, 스테레오 쌍인지). 고른 것이 없으면 nullopt
    inline std::optional<std::pair<int, bool>> chosenChannel (const juce::ComboBox& box)
    {
        const int id = box.getSelectedId();

        if (id <= 0)
            return std::nullopt;

        return id >= channelPairIdBase ? std::pair { id - channelPairIdBase, true } : std::pair { id - 1, false };
    }

    // 버튼(씬 버튼, 프리셋 이름 칸 등)의 오른쪽 위 귀퉁이에 딱 붙는 작은 칸. 왼쪽/아래에만 구분선을 긋는다.
    // edgeInset = 바깥 버튼 테두리 선이 가장자리에서 들어온 만큼 (그 선에 맞춰 붙는다). 안쪽 그림은 drawContent
    struct CornerButton : public LeftClickOnly<juce::Button>
    {
        CornerButton (const juce::String& name, float edgeInset, juce::Colour hoverColour)
            : LeftClickOnly (name), borderInset (edgeInset), activeColour (hoverColour) {}

        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            const auto area = getLocalBounds().toFloat().withTrimmedTop (borderInset).withTrimmedRight (borderInset);

            g.setColour (down        ? activeColour.darker (0.3f)
                       : highlighted ? activeColour.darker (0.1f)
                                     : juce::Colours::black.withAlpha (0.35f));
            g.fillRect (area);

            g.setColour (juce::Colours::grey.withAlpha (0.7f));
            g.drawVerticalLine (0, area.getY(), area.getBottom());
            g.drawHorizontalLine (getHeight() - 1, 0.0f, area.getRight());

            drawContent (g, area, highlighted || down);
        }

        virtual void drawContent (juce::Graphics&, juce::Rectangle<float> area, bool active) = 0;

    private:
        const float borderInset;
        const juce::Colour activeColour;
    };

    // 저장 체크 버튼: 이름 입력칸 오른쪽 위 귀퉁이에 딱 붙는 정사각형 (CornerButton). 누르면 초록
    struct CheckCornerButton final : public CornerButton
    {
        CheckCornerButton (const juce::String& name, float edgeInset)
            : CornerButton (name, edgeInset, juce::Colours::limegreen) {}

        void drawContent (juce::Graphics& g, juce::Rectangle<float> area, bool active) override
        {
            const auto box = area.reduced (area.getWidth() * 0.22f);

            juce::Path check;
            check.startNewSubPath (box.getX(), box.getCentreY());
            check.lineTo (box.getX() + box.getWidth() * 0.38f, box.getBottom());
            check.lineTo (box.getRight(), box.getY());

            g.setColour (juce::Colours::white.withAlpha (active ? 1.0f : 0.85f));
            g.strokePath (check, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    // 이름 편집 시작 연필 버튼: 이름 칸 오른쪽 끝 (CheckCornerButton 과 같은 자리·모양, 편집 중에는 체크 버튼이 대신 보인다)
    struct PencilCornerButton final : public CornerButton
    {
        PencilCornerButton (const juce::String& name, float edgeInset)
            : CornerButton (name, edgeInset, juce::Colours::grey) {}

        void drawContent (juce::Graphics& g, juce::Rectangle<float> area, bool active) override
        {
            // 오른쪽 위 → 왼쪽 아래로 누운 연필 (20 x 20 틀): 몸통 + 지우개 머리
            juce::Path pencil;
            pencil.startNewSubPath (3.0f, 14.0f);
            pencil.lineTo (13.0f, 4.0f);
            pencil.lineTo (17.0f, 8.0f);
            pencil.lineTo (7.0f, 18.0f);
            pencil.lineTo (2.0f, 19.0f);
            pencil.closeSubPath();
            pencil.startNewSubPath (14.0f, 3.0f);
            pencil.lineTo (16.0f, 1.0f);
            pencil.lineTo (20.0f, 5.0f);
            pencil.lineTo (18.0f, 7.0f);
            pencil.closeSubPath();

            const auto box = area.reduced (area.getWidth() * 0.25f);
            pencil.applyTransform (pencil.getTransformToScaleToFit (box, true));
            g.setColour (juce::Colours::white.withAlpha (active ? 1.0f : 0.85f));
            g.fillPath (pencil);
        }
    };

    // 전원 아이콘 토글 버튼. 켜짐 = onColour, 꺼짐 = 흐린 회색. 누르면 상태가 바뀐다
    //  - PowerButton    : 블록 켜고 끄기 전용 (초록, size)
    //  - SubPowerButton : 블록 안 기능·합류 갈래 켜고 끄기 (빨강, 조금 작게)
    struct PowerButton : public LeftClickOnly<juce::Button>
    {
        static constexpr int size = 50;   // 보이는 크기 (정사각형)

        explicit PowerButton (juce::Colour on = juce::Colours::limegreen) : LeftClickOnly ("Power"), onColour (on)
        {
            setClickingTogglesState (true);
        }

        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            auto bounds = getLocalBounds().toFloat().reduced (1.5f);
            const bool on = getToggleState();

            auto colour = on ? onColour : juce::Colours::grey.darker (0.3f);
            if (! isEnabled())
                colour = juce::Colours::grey.darker (0.8f);
            else if (down)
                colour = colour.darker (0.3f);
            else if (highlighted)
                colour = colour.brighter (0.3f);

            g.setColour (juce::Colours::black.withAlpha (on && isEnabled() ? 0.35f : 0.2f));
            g.fillRect (bounds);
            g.setColour (colour.withAlpha (0.6f));
            strokeRect (g, bounds, 1.0f);

            // 전원 기호: 위가 열린 원 + 세로선
            const auto icon = bounds.reduced (bounds.getHeight() * 0.25f);
            const auto centre = icon.getCentre();
            const float radius = icon.getHeight() * 0.5f;
            const float gapAngle = juce::MathConstants<float>::pi / 5.0f;

            juce::Path path;
            path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                                gapAngle, juce::MathConstants<float>::twoPi - gapAngle, true);
            path.startNewSubPath (centre.x, icon.getY() - radius * 0.15f);
            path.lineTo (centre.x, centre.y);

            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

    private:
        const juce::Colour onColour;
    };

    struct SubPowerButton final : public PowerButton
    {
        static constexpr int size = 40;   // 블록 전원(50)보다 조금 작게

        SubPowerButton() : PowerButton (juce::Colours::red) {}
    };

    // 이름 편집용 Label. 편집 중에는 모달이 되어 바깥 클릭이 컴포넌트에 닿기 전에 편집을 끝내는데,
    // allowWhileEditing 이 허락한 컴포넌트(저장 체크 버튼)의 클릭만은 그대로 통과시킨다 (그래야 체크로 저장할 수 있다)
    struct PassThroughLabel final : public juce::Label
    {
        std::function<bool (const juce::Component*)> allowWhileEditing;

        bool canModalEventBeSentToComponent (const juce::Component* target) override
        {
            return allowWhileEditing != nullptr && allowWhileEditing (target);
        }

        // 입력칸의 오른쪽 클릭 메뉴(잘라내기/복사/붙여넣기)는 쓰지 않는다 (마우스 규칙)
        void editorShown (juce::TextEditor* editor) override
        {
            editor->setPopupMenuEnabled (false);
            juce::Label::editorShown (editor);
        }

        // 저장 (체크 버튼·Enter) = 이름을 바꾸는 조작: 글자가 그대로여도 onCommit 을 부른다 (조작했으면 Undo).
        // Esc·바깥 클릭은 취소라 부르지 않는다. (Label 의 onTextChange 는 글자가 바뀌었을 때만 와서 쓰지 않는다)
        std::function<void (const juce::String&)> onCommit;

        void commit()
        {
            if (auto* editor = getCurrentTextEditor())
            {
                const auto text = editor->getText();
                hideEditor (false);

                if (onCommit)
                    onCommit (text);
            }
        }

        void textEditorReturnKeyPressed (juce::TextEditor&) override { commit(); }
    };

    // 편집 슬라이더 (파라미터 노브, 합류 레벨): 값을 바꾸려는 조작(끌기 또는 더블클릭)이 끝났을 때만 onEditEnd.
    // 누르고 떼기만 하면 부르지 않는다 (조작이 아니라 Undo 도 없다). JUCE 의 onDragEnd 는 누르고 떼기만 해도 와서 직접 쓰지 않는다.
    // 더블클릭은 JUCE 가 그 안에서 드래그 시작·끝을 보내므로 거기서 한 번, 이어지는 뗌은 조작이 아니다
    struct EditSlider : public LeftClickOnly<juce::Slider>
    {
        std::function<void()> onEditEnd;

        EditSlider()
        {
            onDragEnd = [this]
            {
                if (std::exchange (operated, false) && onEditEnd)
                    onEditEnd();
            };
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            operated = false;
            LeftClickOnly::mouseDown (e);
        }

        // JUCE 는 커서가 움직였을 때만 mouseDrag 를 보낸다 (값이 바뀔 수 있는 건 이때뿐)
        void mouseDrag (const juce::MouseEvent& e) override
        {
            operated = operated || isLeftClick (e);
            LeftClickOnly::mouseDrag (e);
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            operated = operated || isLeftClick (e);
            LeftClickOnly::mouseDoubleClick (e);
        }

    private:
        bool operated = false;
    };

    // 노브 공용 외형 (상태바 볼륨 노브, 파라미터 노브): 노브 몸통 + 호(맨 왼쪽 ~ 현재 값) + 지시선
    struct KnobLookAndFeel final : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override
        {
            // 굵기·여백은 지름에 비례 (지름 44 px 정도의 작은 노브에서도 잘리지 않게)
            const auto radius = (float) juce::jmin (width, height) * 0.5f;
            const auto arcThickness = juce::jlimit (2.5f, 4.0f, radius * 0.15f);
            const auto arcGap = juce::jlimit (1.5f, 3.0f, radius * 0.08f);   // 호와 몸통 사이 여백

            const auto cx = (float) x + (float) width * 0.5f;
            const auto cy = (float) y + (float) height * 0.5f;
            const auto arcRadius = radius - arcThickness;
            const auto bodyRadius = arcRadius - arcThickness * 0.5f - arcGap;

            if (bodyRadius <= 0.0f)
                return;

            // sliderPos 는 skew 가 적용된 위치 (0 dB = 0.5 = 12시)
            const auto toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
            const juce::PathStrokeType stroke (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

            // 1. 몸통
            g.setColour (juce::Colour (0xff2a2a2a));
            g.fillEllipse (cx - bodyRadius, cy - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);

            // 2. 호 트랙 (전체 범위)
            juce::Path track;
            track.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (juce::Colours::darkgrey.darker (0.4f));
            g.strokePath (track, stroke);

            // 3. 값 호 (맨 왼쪽 ~ 현재 값, 단색)
            if (sliderPos > 0.0f)
            {
                juce::Path value;
                value.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, toAngle, true);
                g.setColour (juce::Colour (0xffd9822b));   // Map 의 NAM 타일과 같은 주황
                g.strokePath (value, stroke);
            }

            // 4. 지시선 (각도는 12시 기준 시계 방향). 길이는 몸통 반지름의 약 0.65 배
            auto pointAt = [&] (float r) { return juce::Point<float> (cx + r * std::sin (toAngle), cy - r * std::cos (toAngle)); };

            juce::Path pointer;
            pointer.startNewSubPath (pointAt (bodyRadius * 0.3f));
            pointer.lineTo (pointAt (bodyRadius * 0.95f));
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.strokePath (pointer, juce::PathStrokeType (juce::jlimit (1.5f, 2.5f, radius * 0.1f),
                                                         juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    // 프로그램 화면의 맨 위 컴포넌트: Standalone = 메인 창, 플러그인 = Editor.
    // 모달, 콤보박스 목록, 노브 값 팝업처럼 화면 위에 덮는 것은 여기에 붙인다.
    // 플러그인에서 getTopLevelComponent() 는 Editor 가 아니라 포맷 래퍼의 컴포넌트다 (AU 는 화면을 닫을 때 그 자식을 전부 delete 한다):
    // 거기에 붙이면 우리가 주인인 컴포넌트가 두 번 지워진다
    inline juce::Component* screenRoot (juce::Component& component)
    {
        for (auto* c = &component; c != nullptr; c = c->getParentComponent())
            if (dynamic_cast<juce::AudioProcessorEditor*> (c) != nullptr)
                return c;

        return component.getTopLevelComponent();
    }

    // 앱 기본 LookAndFeel (V4 그대로). 글자 크기는 고정 (자리에 맞춰 줄이지 않는다)
    struct AppLookAndFeel : public juce::LookAndFeel_V4
    {
        // 모서리는 모두 각지게 (앱 전체 원칙): JUCE V4 가 둥글게 그리는 것(버튼, 콤보박스, 스크롤바, 경고창, 툴팁)은 여기서 사각으로.
        // 경고창 테두리는 V4 가 둥글게 그리므로 색을 투명으로 두고 drawAlertBox 에서 사각으로 직접 그린다
        AppLookAndFeel()
        {
            setColour (juce::AlertWindow::outlineColourId, juce::Colours::transparentBlack);
        }

        void initialiseFonts()
        {
            if (fontsInitialised)
                return;

            fontsInitialised = true;

            // 글꼴 해석은 화면을 만들기 전에 한 번만 한다. 그리기와 검색에서는 준비된 글꼴을 재사용한다.
            regularTypeface = juce::Typeface::createSystemTypefaceFor (NotoFontData::NotoSansRegular_ttf,
                                                                      NotoFontData::NotoSansRegular_ttfSize);
            boldTypeface = juce::Typeface::createSystemTypefaceFor (NotoFontData::NotoSansBold_ttf,
                                                                   NotoFontData::NotoSansBold_ttfSize);
            jassert (regularTypeface != nullptr && boldTypeface != nullptr);
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& font) override
        {
            if (font.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() && ! font.isItalic())
                if (auto typeface = font.isBold() ? boldTypeface : regularTypeface)
                    return typeface;

            return juce::LookAndFeel_V4::getTypefaceForFont (font);
        }

        // 창 제목 표시줄의 X 도 왼쪽 클릭만 (마우스 규칙). 모양은 LookAndFeel_V4 의 X 그대로 (V4 버튼 클래스는 JUCE 안에 숨어 있어 상속할 수 없다)
        struct WindowCloseButton final : public LeftClickOnly<juce::Button>
        {
            WindowCloseButton() : LeftClickOnly ("close") {}

            void paintButton (juce::Graphics& g, bool highlighted, bool down) override
            {
                const auto colour = juce::Colour (0xff9a131d);
                auto background = juce::Colours::grey;

                if (auto* lf = dynamic_cast<juce::LookAndFeel_V4*> (&getLookAndFeel()))
                    background = lf->getCurrentColourScheme().getUIColour (juce::LookAndFeel_V4::ColourScheme::widgetBackground);

                g.fillAll (background);
                g.setColour (! isEnabled() || down ? colour.withAlpha (0.6f) : colour);

                if (highlighted)
                {
                    g.fillAll();
                    g.setColour (background);
                }

                juce::Path cross;
                cross.addLineSegment ({ 0.0f, 0.0f, 1.0f, 1.0f }, 0.15f);
                cross.addLineSegment ({ 1.0f, 0.0f, 0.0f, 1.0f }, 0.15f);

                const auto area = juce::Justification (juce::Justification::centred)
                                      .appliedToRectangle (juce::Rectangle<int> (getHeight(), getHeight()), getLocalBounds())
                                      .toFloat().reduced ((float) getHeight() * 0.3f);
                g.fillPath (cross, cross.getTransformToScaleToFit (area, true));
            }
        };

        juce::Button* createDocumentWindowButton (int buttonType) override
        {
            if (buttonType == juce::DocumentWindow::closeButton)
                return new WindowCloseButton();

            return juce::LookAndFeel_V4::createDocumentWindowButton (buttonType);
        }

        // 토글이 켜진 TextButton (Copy / Swap, MUTE) = 켜짐 표시: buttonOnColourId 바탕 + textColourOnId 2 px 테두리
        void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background,
                                   bool highlighted, bool down) override
        {
            if (hoverHighlightDisabled (button))
                highlighted = down = false;

            if (! button.getToggleState())
            {
                // V4 와 같은 색·테두리, 모서리만 각지게
                const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
                auto base = background.withMultipliedSaturation (button.hasKeyboardFocus (true) ? 1.3f : 0.9f)
                                      .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f);

                if (down || highlighted)
                    base = base.contrasting (down ? 0.2f : 0.05f);

                g.setColour (base);
                g.fillRect (bounds);
                g.setColour (button.findColour (juce::ComboBox::outlineColourId));
                strokeRect (g, bounds, 1.0f);
                return;
            }

            auto fill = background;
            if (down)
                fill = fill.brighter (0.2f);
            else if (highlighted)
                fill = fill.brighter (0.1f);

            style::drawIndicatorBox (g, button.getLocalBounds().toFloat(), fill, button.findColour (juce::TextButton::textColourOnId));
        }

        // V4 와 같은 모양, 모서리만 각지게
        void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
        {
            const juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
            g.fillRect (bounds);
            g.setColour (box.findColour (juce::ComboBox::outlineColourId));
            strokeRect (g, bounds.reduced (0.5f), 1.0f);

            const juce::Rectangle<int> arrowZone (width - 30, 0, 20, height);
            juce::Path arrow;
            arrow.startNewSubPath ((float) arrowZone.getX() + 3.0f, (float) arrowZone.getCentreY() - 2.0f);
            arrow.lineTo ((float) arrowZone.getCentreX(), (float) arrowZone.getCentreY() + 3.0f);
            arrow.lineTo ((float) arrowZone.getRight() - 3.0f, (float) arrowZone.getCentreY() - 2.0f);
            g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 0.9f : 0.2f));
            g.strokePath (arrow, juce::PathStrokeType (2.0f));
        }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar& scrollbar, int x, int y, int width, int height,
                            bool isScrollbarVertical, int thumbStartPosition, int thumbSize, bool isMouseOver, bool) override
        {
            const auto thumb = isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                                   : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height);
            const auto colour = scrollbar.findColour (juce::ScrollBar::thumbColourId);
            g.setColour (isMouseOver ? colour.brighter (0.25f) : colour);
            g.fillRect (thumb.reduced (1));
        }

        // V4 는 둥글게 그리므로: 사각 바탕과 사각 테두리를 먼저 그리고 V4 를 그 위에 (V4 테두리는 투명, 바탕은 둥근 안쪽만 덮는다)
        void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& textLayout) override
        {
            const auto bounds = alert.getLocalBounds().toFloat();
            g.setColour (alert.findColour (juce::AlertWindow::backgroundColourId));
            g.fillRect (bounds);
            g.setColour (getCurrentColourScheme().getUIColour (juce::LookAndFeel_V4::ColourScheme::UIColour::outline));
            strokeRect (g, bounds, 2.0f);
            juce::LookAndFeel_V4::drawAlertBox (g, alert, textArea, textLayout);
        }

        // 툴팁: 사각 바탕을 먼저 깔아 V4 의 둥근 바탕 모서리를 채운다 (V4 툴팁 테두리는 원래 투명)
        void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
        {
            g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
            g.fillRect (0, 0, width, height);
            juce::LookAndFeel_V4::drawTooltip (g, text, width, height);
        }

        // 팝업 메뉴 (콤보박스 목록)도 모달 창처럼 별도 창이 아니라 프로그램 화면 맨 위 컴포넌트의 자식으로 (embedModal 과 같은 이유:
        // 플러그인에서 별도 창은 호스트와 다른 프로세스의 창이라 보이지 않는다)
        juce::Component* getParentComponentForMenuOptions (const juce::PopupMenu::Options& options) override
        {
            if (auto* parent = options.getParentComponent())
                return parent;

            if (auto* target = options.getTargetComponent())
                return screenRoot (*target);

            return nullptr;
        }

        // 글자 크기는 고정 (style::buttonTextSize, style::comboBoxTextSize). 버튼 높이로 계산하지 않는다
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (style::buttonTextSize)); }
        juce::Font getComboBoxFont (juce::ComboBox&) override       { return juce::Font (juce::FontOptions (style::comboBoxTextSize)); }

        // TextButton 글자: 고정 크기로 가운데. \n 이 있으면 그 줄바꿈 그대로, 줄이 넘치면 말줄임 (글꼴을 줄이지 않는다)
        void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
        {
            // 모드 스위치 원칙: 토글이 켜져 있으면 (그 모드에 들어가 있으면) 글자를 굵게
            const juce::Font font (juce::FontOptions (style::buttonTextSize, button.getToggleState() ? juce::Font::bold : juce::Font::plain));

            g.setColour (button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                    : juce::TextButton::textColourOffId)
                             .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
            g.setFont (font);

            const auto area = button.getLocalBounds().reduced (3, 2).toFloat();
            const auto lines = juce::StringArray::fromLines (button.getButtonText().trim());
            const float lineHeight = font.getHeight();
            auto y = area.getCentreY() - lineHeight * (float) lines.size() / 2.0f;

            for (const auto& line : lines)
            {
                g.drawText (line, juce::Rectangle<float> (area.getX(), y, area.getWidth(), lineHeight), juce::Justification::centred, true);
                y += lineHeight;
            }
        }

    private:
        juce::Typeface::Ptr regularTypeface, boldTypeface;
        bool fontsInitialised = false;
    };

    // 모달 창 (경고창, 알림창, ModalWindow, 튜너)은 별도 창이 아니라 프로그램 화면 맨 위 컴포넌트의 자식으로 띄운다
    // (Standalone = 메인 창, 플러그인 = Editor). 별도 창이면 플러그인에서 호스트와 다른 프로세스의 창이 되어
    // 호스트의 플러그인 창을 누르면 그 뒤로 숨는다.
    // 가운데 맞추기(centreAroundComponent)는 부모가 있으면 부모 안 좌표로 계산하므로 이 뒤에 부른다
    inline void embedModal (juce::Component& window, juce::Component* parent)
    {
        if (parent == nullptr)
            return;

        window.removeFromDesktop();
        screenRoot (*parent)->addChildComponent (window);
    }

    // 모달 창이 가운데를 맞출 기준: origin 이 든 창 (설정창 안이면 설정창, 그 밖에는 프로그램 화면)
    inline juce::Component* modalAnchor (juce::Component& origin)
    {
        if (auto* window = origin.findParentComponentOfClass<juce::TopLevelWindow>())
            return window;

        return screenRoot (origin);
    }

    // AlertWindow 와 같은 모양의 경고창 / 알림창. 버튼만 LeftClickOnly 로 직접 만든다 (AlertWindow::addButton 은 JUCE TextButton 을 만든다).
    // 버튼 자리는 AlertWindow::updateLayout 과 같다: 버튼 높이만큼 빈 칸(spacer)을 넣어 창 크기를 맞추고, 아래 95 % 선에 가운데 정렬
    //  content 가 있으면 글과 버튼 사이에 넣는다. closeWithKeys 면 Esc / Enter 도 첫 버튼 값으로 닫는다 (알림창)
    class LeftClickAlertWindow final : public LeftClickOnly<juce::AlertWindow>
    {
    public:
        LeftClickAlertWindow (const juce::String& title, const juce::String& message, juce::Component* associatedComponent,
                              const std::vector<std::pair<juce::String, int>>& buttonList,
                              juce::MessageBoxIconType icon = juce::MessageBoxIconType::WarningIcon,
                              std::unique_ptr<juce::Component> contentToOwn = nullptr, bool closeWithKeys = false)
            : LeftClickOnly (title, message, icon, associatedComponent),
              content (std::move (contentToOwn)),
              keyResult (closeWithKeys && ! buttonList.empty() ? std::optional<int> (buttonList.front().second) : std::nullopt)
        {
            embedModal (*this, associatedComponent);

            if (content != nullptr)
                addCustomComponent (content.get());

            for (const auto& [name, result] : buttonList)
            {
                auto* button = buttons.add (new LeftClickOnly<juce::TextButton> (name));
                button->onClick = [this, value = result] { exitModalState (value); };
                addAndMakeVisible (button);
            }

            juce::Array<juce::TextButton*> buttonArray (buttons.begin(), buttons.size());
            const auto widths = getLookAndFeel().getWidthsForTextButtons (*this, buttonArray);
            const auto height = getLookAndFeel().getAlertWindowButtonHeight();
            int totalWidth = 40;

            for (int i = 0; i < buttons.size(); ++i)
            {
                buttons[i]->setSize (widths[i], height);
                totalWidth += 16 + widths[i];
            }

            spacer.setSize (totalWidth * 80 / 100, 10 + height);
            spacer.setInterceptsMouseClicks (false, false);   // 빈 칸이 버튼과 겹치므로 클릭은 통과시킨다
            addCustomComponent (&spacer);
        }

        void resized() override
        {
            juce::AlertWindow::resized();

            int totalWidth = -spacing;
            for (auto* b : buttons)
                totalWidth += b->getWidth() + spacing;

            auto x = (getWidth() - totalWidth) / 2;

            for (auto* b : buttons)
            {
                b->setTopLeftPosition (x, proportionOfHeight (0.95f) - b->getHeight());
                x += b->getWidth() + spacing;
            }
        }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (keyResult.has_value() && (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey))
            {
                exitModalState (*keyResult);
                return true;
            }

            return juce::AlertWindow::keyPressed (key);
        }

    private:
        static constexpr int spacing = 16;
        std::unique_ptr<juce::Component> content;
        std::optional<int> keyResult;   // Esc / Enter 로 닫을 때의 값 (없으면 버튼으로만 닫힘)
        juce::OwnedArray<juce::TextButton> buttons;
        juce::Component spacer;
    };

    // 경고창을 프로그램 창 가운데에 모달로 띄운다. 버튼으로만 닫힌다 (ESC, X 없음). 버튼을 누르면 onResult (그 버튼의 값)
    inline void showAlert (juce::Component& origin, const juce::String& title, const juce::String& message,
                           const std::vector<std::pair<juce::String, int>>& buttons,
                           std::function<void (int)> onResult = nullptr)
    {
        auto* alert = new LeftClickAlertWindow (title, message, modalAnchor (origin), buttons);
        alert->setEscapeKeyCancels (false);
        alert->enterModalState (true, juce::ModalCallbackFunction::create ([onResult] (int result)
        {
            if (onResult != nullptr)
                onResult (result);
        }), true);
    }

    // 알림창 (사용자가 한 동작의 결과): 같은 자리에 OK 하나, OK / Esc / Enter 어느 것으로도 닫힌다.
    // 아이콘은 결과에 따라: 모두 잘 됨 = 정보(i), 실패가 있음 = 경고(!). list 가 있으면 글 아래에 읽기 전용 목록
    // (모두 볼 수 있게 noticeListRows 줄을 넘으면 스크롤)
    inline void showNotice (juce::Component& origin, const juce::String& title, const juce::String& message,
                            const juce::StringArray& list = {},
                            juce::MessageBoxIconType icon = juce::MessageBoxIconType::InfoIcon)
    {
        constexpr int noticeListRows = 8;      // 목록이 한 번에 보여 주는 최대 줄 수
        constexpr int noticeListWidth = 280;   // AlertWindow 최소 폭 350 의 80 % (커스텀 칸은 폭의 10 % 에서 시작)
        constexpr float noticeListBrighter = 0.3f;   // 목록 바탕 = 알림창 바탕보다 밝은 회색 (같은 색이면 목록 칸이 구분되지 않는다)

        std::unique_ptr<juce::Component> content;

        if (! list.isEmpty())
        {
            auto box = std::make_unique<LeftClickOnly<juce::TextEditor>>();
            box->setMultiLine (true, true);
            box->setReadOnly (true);
            box->setCaretVisible (false);
            box->setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
            box->setScrollbarsShown (true);
            box->setWantsKeyboardFocus (false);   // Esc / Enter 는 알림창이 받는다
            box->setMouseClickGrabsKeyboardFocus (false);
            box->setColour (juce::TextEditor::backgroundColourId,
                            juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::AlertWindow::backgroundColourId).brighter (noticeListBrighter));
            box->setText (list.joinIntoString ("\n"), false);

            const int rows = juce::jmin (list.size(), noticeListRows);
            const auto border = box->getBorder();
            const int height = juce::roundToInt (box->getFont().getHeight() * (float) rows)
                             + border.getTopAndBottom() + box->getTopIndent() * 2;
            box->setSize (noticeListWidth, height);
            content = std::move (box);
        }

        auto* alert = new LeftClickAlertWindow (title, message, modalAnchor (origin), { { "OK", 0 } },
                                                icon, std::move (content), true);
        alert->enterModalState (true, nullptr, true);
    }

    // 모달 창 (설정, Save, Preset Browser). 제목 표시줄 끌기는 왼쪽 클릭만.
    //  - 기본: 내용물의 버튼으로만 닫는다 (제목 표시줄 X 와 ESC 없음)
    //  - closable (Preset Browser): 튜너처럼 X 와 ESC 로도 닫는다 (결과 0)
    // parent 가운데에 뜨고, 내용물이 창을 찾아 exitModalState 를 부르면 닫히면서 스스로 삭제된다
    struct ModalWindow final : public LeftClickOnly<juce::DialogWindow>
    {
        ModalWindow (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent, bool canClose)
            : LeftClickOnly (title,
                             parent != nullptr ? parent->getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId)
                                               : juce::Colours::darkgrey,
                             false,   // ESC 는 escapeKeyPressed 가 받는다 (닫기 버튼 단축키로 걸면 입력칸의 Esc 취소에도 닫힌다)
                             false,   // 별도 창이 아니다 (embedModal)
                             parent != nullptr ? juce::Component::getApproximateScaleFactorForComponent (parent) : 1.0f),
              closable (canClose)
        {
            setContentOwned (content.release(), true);
            embedModal (*this, parent);
            centreAroundComponent (parent, getWidth(), getHeight());
            setResizable (false, false);
            setUsingNativeTitleBar (false);   // JUCE 타이틀바를 써야 닫기 버튼을 없앨 수 있음
            setTitleBarButtonsRequired (closable ? juce::DocumentWindow::closeButton : 0, false);
            setWantsKeyboardFocus (closable);   // 자식 컴포넌트라 직접 포커스를 받아야 ESC 가 온다
        }

        void closeButtonPressed() override { exitModalState (0); }

        bool escapeKeyPressed() override
        {
            if (closable)
                exitModalState (0);

            return closable;
        }

        static void show (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent,
                          bool closable = false)
        {
            // 이 창이 닫히기 전에는 아래 화면을 조작할 수 없음 (닫히면 창은 스스로 삭제)
            (new ModalWindow (title, std::move (content), parent, closable))->enterModalState (true, nullptr, true);
        }

        // 내용물 안에서: 자기가 든 모달 창을 닫는다
        static void close (juce::Component& content, int result = 0)
        {
            if (auto* window = content.findParentComponentOfClass<juce::DialogWindow>())
                window->exitModalState (result);
        }

    private:
        const bool closable;
    };

    // 파일 쓰기 결과 알림 (설정창 Save 의 audio-device.xml). 앱 전체에 상태 하나:
    // 성공하다가 실패로 바뀔 때만 경고 한 번. 실패가 이어지는 동안은 다시 띄우지 않고, 쓰기가 성공하면 다음 실패에 또 띄운다.
    // 시작·종료 때의 쓰기와 settings.json(볼륨)은 알리지 않는다
    inline void reportWriteResult (juce::Component& origin, bool ok, const juce::File& file)
    {
        static bool failing = false;

        if (ok)
        {
            failing = false;
            return;
        }

        if (failing)
            return;

        failing = true;
        showAlert (origin, "Could not save file",
                   file.getFullPathName() + "\n\nCheck disk space and folder permissions. Changes may be lost.",
                   { { "OK", 0 } });
    }

    // 초기화 경고: File not found 창과 같은 모양. [Reset] / [Cancel] 버튼으로만 닫힌다 (ESC, X 없음).
    // Reset 을 누르면 onReset 을 부른다. 프로그램 창 가운데에 띄운다.
    // 리셋 단계 (CLAUDE.md 6절):
    //   큰 리셋   = 씬 여러 개가 한꺼번에 바뀜 (프리셋 이름 메뉴 Reset, Scene Reset) -> 항상 이 경고. 이름 끝에 말줄임표.
    //               메뉴면 구분선 아래, 버튼이면 바 위아래를 꽉 채움
    //   중간 리셋 = 한 씬 안에서 값 여러 개 (씬 메뉴 Reset, Param Reset, Level Reset) -> 경고 없음 (의도한 동작일 가능성이 큼).
    //               버튼이면 큰 리셋 높이의 2/3
    //   작은 리셋 = 값 하나 (노브·슬라이더 더블클릭) -> 경고 없음
    inline void showResetWarning (juce::Component& origin, const juce::String& title, const juce::String& message,
                                  std::function<void()> onReset)
    {
        showAlert (origin, title, message, { { "Reset", 1 }, { "Cancel", 0 } }, [onReset] (int result)
        {
            if (result == 1 && onReset != nullptr)
                onReset();
        });
    }

    // 강조가 사라지는 동안 화면 갱신마다 component 를 다시 그린다 (끝난 뒤 한 번 더 그려 지운다)
    class HighlightRepaint
    {
    public:
        HighlightRepaint (juce::Component& component, std::function<juce::uint32()> getStart)
            : vblank (&component, [this, &component, startOf = std::move (getStart)]
              {
                  const bool on = highlightAlpha (startOf()) > 0.0f;
                  if (on || active)
                      component.repaint();
                  active = on;
              })
        {
        }

    private:
        bool active = false;
        juce::VBlankAttachment vblank;
    };

    // dB 값 글자 (파라미터 노브 팝업, 블록 타일의 중요 값): "+3.0 dB", "0.0 dB", "-3.0 dB".
    // 0.1 단위로 맞춘 뒤 판단해야 -0.04 같은 값이 "-0.0" 으로 보이지 않는다
    inline juce::String dbText (double value)
    {
        const int tenths = juce::roundToInt (value * 10.0);
        const auto text = juce::String (tenths / 10.0, 1) + " dB";
        return tenths > 0 ? "+" + text : tenths == 0 ? juce::String ("0.0 dB") : text;
    }

    // 손으로 친 값 글자에서 숫자를 읽는다 ("+3.0 dB", "-3", "250 hz"). 숫자가 없으면 값 없음 (고치기 취소).
    // "inf" 가 들어 있으면 infValue (최솟값이 -inf 인 컨트롤만 준다), "k" 가 들어 있으면 1000 배 (2.5k = 2500)
    inline std::optional<double> parseValueText (const juce::String& typed, std::optional<double> infValue = {})
    {
        const auto text = typed.trim().toLowerCase();

        if (infValue.has_value() && text.contains ("inf"))
            return infValue;

        if (! text.containsAnyOf ("0123456789"))
            return {};

        return text.getDoubleValue() * (text.containsChar ('k') ? 1000.0 : 1.0);
    }

    // 값 칸: 손으로 고칠 수 있는 값은 모두 이 모양 (어두운 사각 + 테두리 + 값 글자. 볼륨 dB, 합류 레벨 dB, 파라미터 노브 팝업).
    // 마우스를 올리면 테두리가 밝아지고 커서가 글자 커서로 바뀐다. 누르면 그 자리에서 고친다:
    // Enter = onCommit (친 글자 그대로. 숫자 읽기와 범위는 주인이 한다), Esc·바깥 클릭·포커스를 잃음 = 취소
    class ValueField final : public juce::Component
    {
    public:
        static constexpr int padding = 6;   // 글자 양옆 여백

        std::function<void (const juce::String&)> onCommit;
        std::function<void()> onEditingChanged;   // 고치기 시작 / 끝

        ValueField() { setMouseCursor (juce::MouseCursor::IBeamCursor); }

        void setFontSize (float size) { fontSize = size; repaint(); }

        void setText (const juce::String& newText)
        {
            if (text != newText)
            {
                text = newText;
                repaint();
            }
        }

        // 이 글자들이 다 들어가는 폭 (값이 바뀌어도 칸 폭이 흔들리지 않게 가장 긴 값으로 잰다)
        int widthFor (const juce::StringArray& longestTexts) const
        {
            const juce::Font font { juce::FontOptions (fontSize) };
            float width = 0.0f;

            for (const auto& t : longestTexts)
                width = juce::jmax (width, juce::GlyphArrangement::getStringWidth (font, t));

            return (int) std::ceil (width) + 1 + padding * 2;
        }

        bool isEditing() const { return editor != nullptr; }

        void cancelEdit()
        {
            if (editor == nullptr)
                return;

            auto old = std::move (editor);   // 먼저 비운다: 지우는 동안 오는 포커스 알림이 다시 들어오지 않게
            old.reset();
            repaint();

            if (onEditingChanged)
                onEditingChanged();
        }

        void paint (juce::Graphics& g) override
        {
            const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (fill);
            g.fillRect (bounds);
            g.setColour (isMouseOver (true) || isEditing() ? juce::Colours::white.withAlpha (0.9f) : juce::Colours::grey.withAlpha (0.6f));
            strokeRect (g, bounds, 1.0f);

            if (! isEditing())
            {
                g.setColour (juce::Colours::white);
                g.setFont (juce::FontOptions (fontSize));
                g.drawText (text, getLocalBounds(), juce::Justification::centred, false);
            }
        }

        void resized() override
        {
            if (editor != nullptr)
                editor->setBounds (getLocalBounds().reduced (1));
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (isLeftClick (e) && isEnabled())
                startEdit();
        }

    private:
        // 바깥을 누르면 취소 (이름 고치기와 같은 규칙). 떠 있는 동안 다른 곳의 클릭은 취소로만 쓰인다
        struct Editor final : public LeftClickOnly<juce::TextEditor>
        {
            std::function<void()> onOutsideClick;

            void inputAttemptWhenModal() override
            {
                if (onOutsideClick)
                    onOutsideClick();
            }
        };

        void startEdit()
        {
            if (editor != nullptr)
                return;

            editor = std::make_unique<Editor>();
            editor->setMultiLine (false);
            editor->setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
            editor->setFont (juce::FontOptions (fontSize));
            editor->setJustification (juce::Justification::centred);
            editor->setBorder ({});
            editor->setIndents (0, 0);
            editor->setColour (juce::TextEditor::backgroundColourId, fill);
            editor->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            editor->setColour (juce::TextEditor::textColourId, juce::Colours::white);
            editor->setText (text, false);

            editor->onReturnKey = [this]
            {
                const auto typed = editor->getText();
                cancelEdit();

                if (onCommit)
                    onCommit (typed);
            };
            editor->onEscapeKey = [this] { cancelEdit(); };
            editor->onFocusLost = [this] { cancelEdit(); };
            editor->onOutsideClick = [this] { cancelEdit(); };

            addAndMakeVisible (*editor);
            resized();
            editor->enterModalState (false);
            editor->grabKeyboardFocus();
            editor->selectAll();   // 바로 치면 통째로 바뀐다
            repaint();

            if (onEditingChanged)
                onEditingChanged();
        }

        static inline const juce::Colour fill { 0xff1e1e1e };

        juce::String text;
        float fontSize = 13.0f;
        std::unique_ptr<Editor> editor;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ValueField)
    };
}
