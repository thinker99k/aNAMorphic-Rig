#pragma once

#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/parts/ValueText.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>

namespace ar
{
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
                                     : style::cornerButtonFill);
            g.fillRect (area);

            g.setColour (style::cornerButtonLine);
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
            : CornerButton (name, edgeInset, style::cornerCheckOn) {}

        void drawContent (juce::Graphics& g, juce::Rectangle<float> area, bool active) override
        {
            const auto box = area.reduced (area.getWidth() * 0.22f);

            juce::Path check;
            check.startNewSubPath (box.getX(), box.getCentreY());
            check.lineTo (box.getX() + box.getWidth() * 0.38f, box.getBottom());
            check.lineTo (box.getRight(), box.getY());

            g.setColour (style::cornerSymbol.withAlpha (active ? 1.0f : 0.85f));
            g.strokePath (check, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    // 이름 편집 시작 연필 버튼: 이름 칸 오른쪽 끝 (CheckCornerButton 과 같은 자리·모양, 편집 중에는 체크 버튼이 대신 보인다)
    struct PencilCornerButton final : public CornerButton
    {
        PencilCornerButton (const juce::String& name, float edgeInset)
            : CornerButton (name, edgeInset, style::cornerPencilOn) {}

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
            g.setColour (style::cornerSymbol.withAlpha (active ? 1.0f : 0.85f));
            g.fillPath (pencil);
        }
    };

    // 전원 아이콘 토글 버튼. 켜짐 = onColour, 꺼짐 = 흐린 회색. 누르면 상태가 바뀐다
    //  - PowerButton    : 블록 켜고 끄기 전용 (초록, size)
    //  - SubPowerButton : 블록 안 기능·합류 갈래 켜고 끄기 (빨강, 조금 작게)
    struct PowerButton : public LeftClickOnly<juce::Button>
    {
        static constexpr int size = 50;   // 보이는 크기 (정사각형)

        explicit PowerButton (juce::Colour on = style::powerOn) : LeftClickOnly ("Power"), onColour (on)
        {
            setClickingTogglesState (true);
        }

        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            auto bounds = getLocalBounds().toFloat().reduced (1.5f);
            const bool on = getToggleState();

            auto colour = on ? onColour : style::powerOff;
            if (! isEnabled())
                colour = style::disabledColour (style::powerOff);   // 켜짐 표시는 감춘다
            else if (down)
                colour = colour.darker (0.3f);
            else if (highlighted)
                colour = colour.brighter (0.3f);

            g.setColour (style::powerBackground.withAlpha (on && isEnabled() ? 0.35f : 0.2f));
            g.fillRect (bounds);
            g.setColour (colour.withAlpha (0.6f));
            style::strokeRect (g, bounds, 1.0f);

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

        SubPowerButton() : PowerButton (style::subPowerOn) {}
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

    // 강조가 사라지는 동안 화면 갱신마다 component 를 다시 그린다 (끝난 뒤 한 번 더 그려 지운다)
    class HighlightRepaint
    {
    public:
        HighlightRepaint (juce::Component& component, std::function<juce::uint32()> getStart)
            : vblank (&component, [this, &component, startOf = std::move (getStart)]
              {
                  const bool on = style::highlightAlpha (startOf()) > 0.0f;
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

    // 값 칸: 손으로 고칠 수 있는 값은 모두 이 모양 (어두운 사각 + 테두리 + 값 글자. 볼륨 dB, 합류 레벨 dB, 파라미터 노브 팝업).
    // 마우스를 올리면 테두리가 밝아지고 커서가 글자 커서로 바뀐다. 누르면 그 자리에서 고친다:
    // Enter = onCommit (친 글자 그대로. 숫자 읽기와 범위는 주인이 한다), Esc·바깥 클릭·포커스를 잃음 = 취소
    class ValueField final : public juce::Component
    {
    public:
        static constexpr int padding = 6;   // 글자 양옆 여백
        static constexpr int height = 20;   // 칸 높이 (쓰는 곳 모두 같다: 노브 값 팝업, 합류 레벨, BottomBar IN / OUT)

        std::function<void (const juce::String&)> onCommit;
        std::function<void()> onEditingChanged;   // 고치기 시작 / 끝

        ValueField() { setMouseCursor (juce::MouseCursor::IBeamCursor); }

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
            const juce::Font font { juce::FontOptions (style::valueFieldTextSize) };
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
            const bool enabled = isEnabled();   // 비활성이면 비활성 색, 호버 강조 없음 (Style.h 상태 세 단계)
            const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (style::enabledOr (enabled, style::valueFieldFill));
            g.fillRect (bounds);
            g.setColour (enabled && (isMouseOver (true) || isEditing()) ? style::valueFieldBorderHover
                                                                         : style::enabledOr (enabled, style::valueFieldBorder));
            style::strokeRect (g, bounds, 1.0f);

            if (! isEditing())
            {
                g.setColour (style::enabledOr (enabled, style::valueFieldText));
                g.setFont (juce::FontOptions (style::valueFieldTextSize));
                g.drawText (text, getLocalBounds(), juce::Justification::centred, false);
            }
        }

        void resized() override
        {
            if (editor != nullptr)
                editor->setBounds (getLocalBounds().reduced (1));
        }

        // 비활성이면 고치던 것을 취소하고 글자 커서도 보이지 않는다
        void enablementChanged() override
        {
            if (! isEnabled())
                cancelEdit();

            setMouseCursor (isEnabled() ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
            repaint();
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
            editor->setFont (juce::FontOptions (style::valueFieldTextSize));
            editor->setJustification (juce::Justification::centred);
            editor->setBorder ({});
            editor->setIndents (0, 0);
            editor->setColour (juce::TextEditor::backgroundColourId, style::valueFieldFill);
            editor->setColour (juce::TextEditor::outlineColourId, style::valueFieldEditorClear);
            editor->setColour (juce::TextEditor::textColourId, style::valueFieldText);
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


        juce::String text;
        std::unique_ptr<Editor> editor;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ValueField)
    };
}
