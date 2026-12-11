#pragma once

#include "engine/Block.h"
#include "ui/Style.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // Map 의 Tile (블록, IN / OUT), EditFootBar 의 Stomp 칸, 끄는 그림의 모양과 끌기 내용 (Edit 전용)
    namespace tile
    {
        // 블록 = 박스 안 박스 2줄: [머리띠: 종류 (왼쪽) | 중요 값 (오른쪽), 종류 색으로 채움, 흰 굵은 글자] / 본문 [이름 한 줄]
        //   높이 44 = 머리띠 20 + 본문 24. 머리띠 = 굵게 fontSize 14, 본문 = 보통 bodyFontSize 12
        //   - 머리띠: 실제 글꼴의 대문자 높이를 머리띠의 보이는 부분(위 테두리 선 아래 ~ 본문 시작) 가운데에
        //     (대문자에는 아래 획이 없어 줄 가운데에 두면 위로 쏠려 보인다)
        //   - 본문: 글자 칸 하나 (칸 높이 = 글꼴 높이)를 본문 세로 가운데에, 왼쪽 정렬
        constexpr int width = 130;           // 블록 폭
        constexpr int height = 44;

        constexpr int bandHeight = 20;
        constexpr float frameInset = 1.5f, frameThickness = 1.5f;   // 테두리: 블록 가장자리에서 1.5 안쪽에 1.5 px 선 (선택은 selectedThickness)
        constexpr float selectedThickness = 2.5f;
        constexpr float selectedAlpha = 0.6f;   // 선택 테두리는 살짝 투명하게 (밑의 Stomp 파랑 테두리가 비친다)
        constexpr int textInsetX = 8;        // 좌우 여백
        constexpr float fontSize = 14.0f;    // 머리띠 글자 (굵게)
        constexpr float bodyFontSize = 12.0f;   // 본문 글자 (파일명, IN / OUT 채널)

        // 미지정 블록: 어두운 회색 머리띠 "EMPTY" (IN / OUT 의 테마 회청색과 구분) + 검정보다 살짝 밝은 본문에 "Passthrough" (소리 그대로 통과)
        const juce::Colour emptyFill (0xff1e1e1e);
        const juce::Colour emptyBand (0xff555555);

        // IN / OUT: 앱 테마 색 (JUCE LookAndFeel_V4 다크) = 머리띠·테두리 = 테두리색, 본문 = 콤보박스 바탕
        const juce::Colour endpointBand (0xff8e989b);
        const juce::Colour endpointFill (0xff263238);
        inline const juce::String emptyText { "Passthrough" };

        inline juce::Colour colourFor (BlockType t)
        {
            switch (t)
            {
                case BlockType::Nam:  return juce::Colour (0xffd9822b);
                case BlockType::Ir:   return juce::Colour (0xff4a8a52);   // Celestion Greenback 뒤판 같은 탁한 초록 (Stomp 강조 파랑과 구분)
                case BlockType::None: break;
            }

            return emptyBand;   // 미지정 블록
        }

        inline juce::String labelFor (BlockType t)
        {
            switch (t)
            {
                case BlockType::Nam:  return "NAM";
                case BlockType::Ir:   return "IR";
                case BlockType::None: break;
            }

            return "EMPTY";
        }

        inline juce::Rectangle<int> band (juce::Rectangle<int> area) { return area.withHeight (bandHeight); }

        inline juce::Font headerFont() { return juce::Font (juce::FontOptions (fontSize, juce::Font::bold)); }
        inline juce::Font nameFont()   { return juce::Font (juce::FontOptions (bodyFontSize)); }

        // 글꼴의 대문자 높이 (실제 그린 "H" 윤곽의 높이). 글꼴은 OS 마다 다르므로 잰다.
        // (GlyphArrangement::getBoundingBox 는 글자 칸 = ascent + descent 를 돌려줘 대문자 높이가 아니다)
        inline float capHeight (const juce::Font& font)
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (font, "H", 0.0f, 0.0f);
            juce::Path outline;
            glyphs.createPath (outline);
            return outline.getBounds().getHeight();
        }

        // 머리띠의 보이는 부분 (scale 1 기준, 블록 위 끝에서): 테두리가 머리띠와 같은 색이라 위 테두리 선의 바깥 끝
        // (frameInset - frameThickness / 2) 부터 bandHeight 까지가 한 색으로 보인다
        constexpr float bandVisibleTop = frameInset - frameThickness * 0.5f;

        // 머리띠 글자 한 줄: 대문자 ("H") 윤곽이 보이는 머리띠 [top, bottom] 의 세로 가운데에 오도록 baseline 을 정해,
        // 글자 칸 반올림 없이 그 baseline 에 그린다. 가로는 [left, right] 안에서 왼쪽 / 가운데 / 오른쪽
        inline void drawBandText (juce::Graphics& g, const juce::String& text, const juce::Font& font,
                                  float left, float right, float top, float bottom, juce::Justification justification)
        {
            if (text.isEmpty())
                return;

            const float baseline = (top + bottom) * 0.5f + capHeight (font) * 0.5f;
            const float textWidth = juce::GlyphArrangement::getStringWidth (font, text);
            const float x = justification.testFlags (juce::Justification::right) ? right - textWidth
                          : justification.testFlags (juce::Justification::horizontallyCentred) ? (left + right - textWidth) * 0.5f
                                                                                                : left;
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (font, text, x, baseline);
            glyphs.draw (g);
        }

        inline juce::Rectangle<int> body (juce::Rectangle<int> area) { return area.withTrimmedTop (bandHeight); }

        // 본문 글자 칸 하나 (이름), 본문 세로 가운데에
        inline juce::Rectangle<int> nameLine (juce::Rectangle<int> area)
        {
            const auto inner = body (area).toFloat().reduced ((float) textInsetX, 0.0f);
            const float h = nameFont().getHeight();
            return inner.withY (inner.getY() + (inner.getHeight() - h) * 0.5f).withHeight (h).getSmallestIntegerContainer();
        }

        // 로딩 실패 표시: 블록 위에 굵은 빨간 대각선 하나 (테두리와 같은 굵기)
        constexpr float errorThickness = 4.0f;

        inline void drawErrorSlash (juce::Graphics& g, juce::Rectangle<float> bounds)
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRectangle (bounds);
            g.reduceClipRegion (clip);

            g.setColour (juce::Colours::red);
            g.drawLine (bounds.getX(), bounds.getBottom(), bounds.getRight(), bounds.getY(), errorThickness);
        }

        inline void drawBlockBackground (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour fill)
        {
            g.setColour (fill);
            g.fillRect (area.toFloat().reduced (frameInset));
        }

        // 꺼진 블록(바이패스)·꺼진 갈래 안 블록의 색 (Map, Stomp 칸)
        inline juce::Colour dimmed (juce::Colour c) { return c.withSaturation (0.1f).darker (0.5f); }
        inline juce::Colour dimmedText() { return juce::Colours::white.darker (0.5f); }

        // 머리띠 글자 자리 (Edit). Live Pad 는 PadGrid 가 따로 그린다.
        //  쓰는 곳: Map 블록·IN / OUT 머리띠 (종류, 중요 값), EditFootBar Stomp 칸 머리띠, Scene 칸 왼쪽 위 번호.
        //  area 위쪽 bandHeight x scale 줄, 좌우 textInsetX x scale 안쪽, 세로 = 보이는 머리띠 가운데 (drawBandText)
        inline void drawBandLabel (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Rectangle<int> area,
                                   float scale = 1.0f, juce::Justification justification = juce::Justification::left)
        {
            const float inset = (float) textInsetX * scale;
            drawBandText (g, text, font, (float) area.getX() + inset, (float) area.getRight() - inset,
                          (float) area.getY() + bandVisibleTop * scale, (float) area.getY() + (float) bandHeight * scale,
                          justification);
        }

        // 머리띠: 종류 색으로 채운 윗줄 + 흰 종류 글자 (굵게), value 가 있으면 오른쪽 끝에 (굵게)
        // textColour: 꺼진 블록은 흐린 흰색. justification: 블록은 왼쪽, IN / OUT 은 가운데
        inline void drawBlockHeader (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, juce::Colour colour,
                                     juce::Colour textColour = juce::Colours::white,
                                     juce::Justification justification = juce::Justification::centredLeft,
                                     const juce::String& value = {})
        {
            const auto strip = band (area).toFloat().reduced (frameInset, 0).withTrimmedTop (frameInset);
            g.setColour (colour);
            g.fillRect (strip);

            g.setColour (textColour);
            drawBandLabel (g, value, headerFont(), area, 1.0f, juce::Justification::right);
            drawBandLabel (g, text, headerFont(), area, 1.0f, justification);
        }

        // 본문 한 줄: 이름 (보통 흰색). 넘치면 말줄임
        inline void drawBlockText (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& name, juce::Colour nameColour)
        {
            g.setColour (nameColour);
            g.setFont (nameFont());
            g.drawText (name, nameLine (area), juce::Justification::centredLeft, true);
        }

        // 테두리: border 1.5 px. Stomp 에 묶인 블록 (Edit Stomp 모드) = Stomp 파랑 2.5 px.
        // 선택 = 그 위에 살짝 투명한 흰색 2.5 px (Stomp 파랑이 먼저 보이고 선택이 덮는다).
        // 오류 = 굵은 빨간 대각선 + 같은 굵기의 빨간 테두리 (선택·Stomp 까지 되어 있으면 그 바깥에)
        inline void drawBlockFrame (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour border, bool selected, bool failed,
                                    bool stompBound = false)
        {
            const auto bounds = area.toFloat().reduced (frameInset);

            if (failed)
            {
                const auto inner = selected || stompBound ? bounds.reduced (selectedThickness) : bounds;
                drawErrorSlash (g, inner);
                g.setColour (juce::Colours::red);
                strokeRect (g, inner.reduced (errorThickness * 0.5f - 0.75f), errorThickness);
            }

            if (stompBound)
            {
                g.setColour (style::stompBoundBorder);
                strokeRect (g, bounds, selectedThickness);
            }
            else if (! failed)
            {
                g.setColour (border);
                strokeRect (g, bounds, frameThickness);
            }

            if (selected)
            {
                g.setColour (juce::Colours::white.withAlpha (selectedAlpha));
                strokeRect (g, bounds, selectedThickness);
            }
        }

        // Stomp 칸 (EditFootBar, EditFootBar 에서 끄는 그림): 블록 모양을 칸 크기로. 머리띠 = 종류 (왼쪽, 블록과 같게), 본문 = 파일명
        // (가운데, 고정 글꼴로 줄마다 채우고 넘치면 말줄임, drawWrappedText). 중요 값·칸 번호 없음. 꺼진 블록은 Map 처럼 흐리게.
        // scale = 머리띠 높이·여백·테두리 배율 (EditFootBar 1), header / nameFont = 종류 / 파일명 글꼴
        inline void drawStomp (juce::Graphics& g, juce::Rectangle<int> area, BlockType type, const juce::String& name, bool off,
                               float scale, const juce::Font& header, const juce::Font& nameFont)
        {
            const bool none = type == BlockType::None;
            const auto colour = off ? dimmed (colourFor (type)) : colourFor (type);
            const auto textColour = off ? dimmedText() : juce::Colours::white;
            const auto bounds = area.toFloat().reduced (frameInset * scale);
            const float band = (float) bandHeight * scale;

            g.setColour (none ? emptyFill : colour.darker (0.75f));
            g.fillRect (bounds);

            g.setColour (colour);
            g.fillRect (bounds.withHeight (band - frameInset * scale));

            // 머리띠 글자: 대문자 높이를 머리띠의 보이는 부분 가운데에 (drawBlockHeader 와 같은 방법)
            g.setColour (textColour);
            drawBandLabel (g, labelFor (type), header, area, scale);

            const auto body = area.toFloat().withTrimmedTop (band).reduced ((float) textInsetX * scale, 2.0f * scale);
            drawWrappedText (g, none ? emptyText : name, body, nameFont);

            g.setColour (none ? juce::Colours::grey.darker() : colour);
            strokeRect (g, bounds, frameThickness * scale);
        }

        // 끌어 놓기 내용 (DragAndDropContainer 의 sourceDescription).
        //  Selector 항목 : { "source": "library", "type": "nam" / "ir" / "none", "file": 절대 경로 }
        //  Map 블록 : { "source": "map", "slot": 슬롯 id }
        inline juce::var libraryDrag (BlockType type, const juce::File& file)
        {
            auto obj = std::make_unique<juce::DynamicObject>();
            obj->setProperty ("source", "library");
            obj->setProperty ("type", toString (type));
            obj->setProperty ("file", file.getFullPathName());
            return juce::var (obj.release());
        }

        inline juce::var mapDrag (juce::uint64 slotId)
        {
            auto obj = std::make_unique<juce::DynamicObject>();
            obj->setProperty ("source", "map");
            obj->setProperty ("slot", juce::String (slotId));   // var 에 uint64 가 없어서 문자열로
            return juce::var (obj.release());
        }

        // 끄는 동안 커서에 붙는 블록 그림의 불투명도 (밑의 놓을 자리 표시가 비쳐 보이게)
        constexpr float dragImageAlpha = 0.70f;

        // 끄는 그림의 표시: 블록 오른쪽 위 꼭짓점에서 안쪽으로 markInset 들어간 곳을 중심으로 원 하나
        //  드래그앤드롭 원칙 (n개에서): 추가 n→n+1 / 삭제 n→n−1 / 스왑 있는 둘이 맞바뀜 / 이동 있는 하나가 빈 자리로 /
        //                              대체 있는 하나가 새것으로 / 복제 있는 하나가 다른 있는 하나로 덮어씌워짐
        //  - remove : 빨간 원 + 흰 X (삭제: Map 블록·Stomp 칸을 둘레 밖에서 뗄 때)
        //  - add    : 초록 원 + 흰 + (추가·복제: Selector 항목, EditFootBar 칸 위 절반, Map 블록 → 빈 Stomp 칸)
        //  - replace: 어두운 노란 원 + 흰 ↔ (대체: Selector 항목을 기존 블록 위에, Map 블록 → 묶인 Stomp 칸)
        //  - swap   : 어두운 노란 원 + 흰 ⇄ (스왑: Map 블록을 다른 블록 위에, EditFootBar 칸 아래 절반)
        //  - none   : 이동 (표시 없음, 놓을 자리 강조만)
        // 원이 블록 밖으로 나가므로 끄는 그림은 사방에 (반지름 - 안쪽) 만큼 여백을 둔다: 표시가 바뀌어도 블록 위치가 그대로, 그림 가운데 = 블록 가운데
        enum class DragMark { none, remove, add, replace, swap };
        constexpr float markRadius = 10.0f, markInset = 3.0f;

        // 표시 기호만 (X / + / ↔ / ⇄), 지금 색으로. arm = 가운데에서 팔 끝까지. 끄는 그림의 원 안과 EditFootBar 놓을 자리 힌트가 같이 쓴다
        inline void drawMarkSymbol (juce::Graphics& g, juce::Point<float> centre, DragMark mark, float arm, float thickness = 2.0f)
        {
            if (mark == DragMark::remove)
            {
                const float d = arm * 0.9f;
                g.drawLine (centre.x - d, centre.y - d, centre.x + d, centre.y + d, thickness);
                g.drawLine (centre.x + d, centre.y - d, centre.x - d, centre.y + d, thickness);
            }
            else if (mark == DragMark::add)
            {
                g.drawLine (centre.x - arm, centre.y, centre.x + arm, centre.y, thickness);
                g.drawLine (centre.x, centre.y - arm, centre.x, centre.y + arm, thickness);
            }
            else if (mark == DragMark::replace || mark == DragMark::swap)
            {
                // 가로 화살표: replace = ↔ (한 줄, 양쪽 화살촉), swap = ⇄ (위 →, 아래 ←). 화살촉·줄 간격은 arm 에 비례 (arm 4.5 에서 3)
                const float h = arm * 0.667f;

                const auto arrow = [&] (float y, bool right, bool left)
                {
                    g.drawLine (centre.x - arm, y, centre.x + arm, y, thickness);

                    if (right)
                    {
                        juce::Path head;
                        head.addTriangle (centre.x + arm + h * 0.5f, y, centre.x + arm - h, y - h, centre.x + arm - h, y + h);
                        g.fillPath (head);
                    }

                    if (left)
                    {
                        juce::Path head;
                        head.addTriangle (centre.x - arm - h * 0.5f, y, centre.x - arm + h, y - h, centre.x - arm + h, y + h);
                        g.fillPath (head);
                    }
                };

                if (mark == DragMark::replace)
                {
                    arrow (centre.y, true, true);
                }
                else
                {
                    arrow (centre.y - h, true, false);
                    arrow (centre.y + h, false, true);
                }
            }
        }

        inline juce::Image createDragImage (const juce::Image& block, DragMark mark)
        {
            const int pad = (int) std::ceil (markRadius - markInset);
            juce::Image image (juce::Image::ARGB, block.getWidth() + 2 * pad, block.getHeight() + 2 * pad, true);
            juce::Graphics g (image);
            g.drawImageAt (block, pad, pad);

            if (mark != DragMark::none)
            {
                const juce::Point<float> centre ((float) (pad + block.getWidth()) - markInset, (float) pad + markInset);
                g.setColour (mark == DragMark::remove ? juce::Colours::red
                           : mark == DragMark::add  ? juce::Colours::limegreen.darker (0.2f)
                                                    : juce::Colour (0xffc9a227));   // 어두운 노랑 (replace / swap)
                g.fillEllipse (juce::Rectangle<float> (markRadius * 2.0f, markRadius * 2.0f).withCentre (centre));

                g.setColour (juce::Colours::white);
                drawMarkSymbol (g, centre, mark, markRadius * 0.45f);
            }

            image.multiplyAllAlphas (dragImageAlpha);
            return image;
        }

        // 새 블록 그림 (Selector 항목): 미지정 블록은 emptyFill / emptyText, 그 밖은 머리띠 오른쪽에 새 블록의 기본값
        inline juce::Image createBlockImage (BlockType type, const juce::String& name)
        {
            const juce::Rectangle<int> area (width, height);
            juce::Image block (juce::Image::ARGB, width, height, true);
            juce::Graphics g (block);
            const bool none = type == BlockType::None;
            const auto colour = colourFor (type);

            drawBlockBackground (g, area, none ? emptyFill : colour.darker (0.75f));
            drawBlockHeader (g, area, labelFor (type), colour, juce::Colours::white, juce::Justification::centredLeft,
                             none ? juce::String() : dbText (0.0));
            drawBlockText (g, area, none ? emptyText : name, juce::Colours::white);
            drawBlockFrame (g, area, none ? juce::Colours::grey.darker() : colour, false, false);
            return block;
        }

        // Selector 에서 끌 때 커서에 붙는 블록 그림 (mark 표시 포함)
        inline juce::Image createImage (BlockType type, const juce::String& name, DragMark mark = DragMark::add)
        {
            return createDragImage (createBlockImage (type, name), mark);
        }
    }
}
