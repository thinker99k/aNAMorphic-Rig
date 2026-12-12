#include "PadGrid.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        constexpr int columns = 4, rows = 2;
        constexpr int padGap = 10;      // 패드 사이 (가로·세로)
        constexpr int padMargin = padGap;   // 바깥 여백 (위·아래·좌·우): 패드 사이와 같게
        constexpr int padInset = 8;     // 패드 안 여백 (번호·이름 모두 사방 같은 값)
        static_assert (Model::numScenes == columns * rows);

        // 패드 머리띠 (Scene 패드 번호, Stomp 패드 종류가 같은 높이): 위쪽 bandHeight 줄
        constexpr int bandHeight = 40;            // Stomp 패드 머리띠 높이
        constexpr float frameInset = 3.0f, frameThickness = 3.0f;   // Stomp 패드 테두리: 가장자리에서 3 안쪽에 3 px 선
        constexpr float labelInset = 16.0f;       // 본문(파일명) 좌우 여백
        constexpr float bandVisibleTop = frameInset - frameThickness * 0.5f;   // 위 테두리 선의 바깥 끝 (테두리 = 머리띠 색)
        constexpr float bodyInsetY = 4.0f;        // Stomp 패드 본문 (파일명) 위아래 여백


    }

    namespace style
    {
        namespace
        {
            juce::Colour stompColour (BlockType t)
            {
                switch (t)
                {
                    case BlockType::Nam:  return style::padNam;
                    case BlockType::Ir:   return style::padIr;
                    case BlockType::None: break;
                }

                return style::padEmptyBand;
            }

            juce::String stompLabel (BlockType t)
            {
                switch (t)
                {
                    case BlockType::Nam:  return "NAM";
                    case BlockType::Ir:   return "IR";
                    case BlockType::None: break;
                }

                return "EMPTY";
            }

            // 글꼴의 대문자 높이 (실제 그린 "H" 윤곽). 글꼴은 OS 마다 다르므로 잰다
            float capHeight (const juce::Font& font)
            {
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font, "H", 0.0f, 0.0f);
                juce::Path outline;
                glyphs.createPath (outline);
                return outline.getBounds().getHeight();
            }

            // 패드 머리띠 글자 (왼쪽 위): 대문자 윤곽이 보이는 머리띠 가운데에 오도록 baseline 을 정하고,
            // 가로는 글자 윤곽의 왼쪽 여백 = 위 여백 (edge 기준. 글리프 옆 여백까지 빼고 잰다)
            //  Stomp 패드 종류 = 보이는 머리띠 모서리 기준 (위 = 아래 = 왼쪽), Scene 패드 번호 = 패드 모서리 기준 (위 = 왼쪽)
            void drawPadLabel (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Rectangle<int> pad,
                               juce::Point<float> edge)
            {
                const float top = (float) pad.getY() + bandVisibleTop, bottom = (float) (pad.getY() + bandHeight);
                const float cap = capHeight (font);
                const float baseline = (top + bottom) * 0.5f + cap * 0.5f;
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font, text, 0.0f, baseline);
                juce::Path outline;
                glyphs.createPath (outline);
                const float gap = baseline - cap - edge.y;
                glyphs.moveRangeOfGlyphs (0, -1, edge.x + gap - outline.getBounds().getX(), 0.0f);
                glyphs.draw (g);
            }

            // Stomp 패드 (묶인 패드): 머리띠 = 블록 종류 색 + 종류 글자, 본문 = 파일명 (가운데, 고정 글꼴로 줄마다 채우고
            // 넘치면 말줄임). 꺼지면 흐리게
            void drawStompPad (juce::Graphics& g, juce::Rectangle<int> pad, BlockType type, const juce::String& name, bool off,
                               const juce::Font& header, const juce::Font& nameFont)
            {
                const bool none = type == BlockType::None;
                const auto base = style::stompColour (type);
                const auto colour = off ? style::offColour (base) : base;   // 꺼짐 (Style.h 상태 세 단계)
                const auto bounds = pad.toFloat().reduced (frameInset);

                g.setColour (none ? style::padEmptyFill : colour.darker (0.75f));
                g.fillRect (bounds);

                g.setColour (colour);
                g.fillRect (bounds.withHeight ((float) bandHeight - frameInset));

                g.setColour (off ? style::padStompTextOff : style::padStompText);
                style::drawPadLabel (g, style::stompLabel (type), header, pad, pad.getTopLeft().toFloat() + juce::Point<float> (bandVisibleTop, bandVisibleTop));

                const auto body = pad.toFloat().withTrimmedTop ((float) bandHeight).reduced (labelInset, bodyInsetY);
                style::drawWrappedText (g, none ? "Passthrough" : name, body, nameFont);

                g.setColour (none ? style::padEmptyFrame : colour);
                style::strokeRect (g, bounds, frameThickness);
            }
        }
    }

    PadGrid::PadGrid (Model& m) : model (m)
    {
        model.addChangeListener (this);
    }

    PadGrid::~PadGrid()
    {
        model.removeChangeListener (this);
    }

    void PadGrid::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        repaint();   // 현재 씬 / 켜진 Stomp 강조와 이름
    }

    void PadGrid::resized()
    {
        // 여백과 간격은 고정, 남는 크기를 나눠 갖는다. float 로 계산한 뒤 가장자리를 반올림 (양 끝은 정확히 여백에 닿는다)
        const auto area = getLocalBounds().reduced (padMargin);
        const float cellW = (float) (area.getWidth() - (columns - 1) * padGap) / (float) columns;
        const float cellH = (float) (area.getHeight() - (rows - 1) * padGap) / (float) rows;

        for (int i = 0; i < Model::numScenes; ++i)
        {
            const int c = i % columns, r = i / columns;
            const float x = (float) area.getX() + (float) c * (cellW + (float) padGap);
            const float y = (float) area.getY() + (float) r * (cellH + (float) padGap);
            padBounds[(size_t) i] = juce::Rectangle<int>::leftTopRightBottom (juce::roundToInt (x), juce::roundToInt (y),
                                                                              juce::roundToInt (x + cellW), juce::roundToInt (y + cellH));
        }
    }

    void PadGrid::paint (juce::Graphics& g)
    {
        const int current = model.getCurrentScene();
        const bool stomp = model.isStompMode();

        // 글꼴은 패드마다 만들지 않고 한 번만
        const auto numberFont = style::boldFont (style::padNumberSize);
        const auto nameFont = juce::Font (juce::FontOptions (style::padNameSize));   // 씬 이름·Stomp 파일명 모두 보통 굵기

        for (int i = 0; i < Model::numScenes; ++i)
        {
            const auto pad = padBounds[(size_t) i];
            const auto area = pad.toFloat();

            // Stomp: 묶인 패드 = 블록 모양 (번호·중요 값 없음, 꺼지면 흐리게), 안 묶인 패드 = 빈 패드
            if (stomp)
            {
                if (const auto* bound = model.getStompSlot (i))
                {
                    style::drawStompPad (g, pad, bound->type, Model::shortName (*bound), ! model.isStompOn (i),
                                  style::boldFont (style::padStompHeaderSize), nameFont);
                }
                else
                {
                    g.setColour (style::padFill);
                    g.fillRect (area);
                    g.setColour (style::padBorder);
                    style::strokeRect (g, area.reduced (0.5f), 1.0f);
                }

                continue;
            }

            const bool active = i == current;
            const float thickness = active ? 2.0f : 1.0f;

            g.setColour (active ? style::padActiveFill : style::padFill);
            g.fillRect (area);
            g.setColour (active ? style::padActiveBorder : style::padBorder);
            style::strokeRect (g, area.reduced (thickness / 2.0f), thickness);

            const auto inner = pad.reduced (padInset);
            const auto textColour = active ? style::padTextDark : style::padTextLight;
            g.setColour (textColour);
            style::drawPadLabel (g, juce::String (i + 1), numberFont, pad, pad.getTopLeft().toFloat());   // 패드 모서리 기준

            // 이름: 가운데 (고정 글꼴로 줄마다 채우고 넘치면 말줄임. 번호 줄만큼 위아래를 똑같이 비운다)
            style::drawWrappedText (g, model.getSceneName (i), inner.reduced (0, juce::roundToInt (numberFont.getHeight())).toFloat(), nameFont);
        }
    }

    void PadGrid::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e))
            return;

        for (int i = 0; i < Model::numScenes; ++i)
        {
            if (padBounds[(size_t) i].contains (e.getPosition()))
            {
                if (model.isStompMode())
                    model.toggleStomp (i);
                else if (i != model.getCurrentScene())
                    model.selectScene (i);
                return;
            }
        }
    }
}
