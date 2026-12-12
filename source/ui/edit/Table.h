#pragma once

#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar::style::table
{
    // 표(TableListBox) 공통 모양 (Selector 의 표, Preset Browser 가 같이 쓴다)
    constexpr int rowHeight = 24;

    // 표 오른쪽 버튼 줄 (Selector, Preset Browser 같은 모양): 버튼·검색칸 한 칸 높이, 줄 폭 = 메인 창 14칸 격자의 1.5칸
    constexpr int buttonHeight = 28;
    constexpr float sideColumnCells = 1.5f;

    // 행 바탕의 불투명도 (색은 LookAndFeel 강조색 그대로): 고른 행 0.6, 쓰이고 있는 행 0.3
    constexpr float selectedRowAlpha = 0.6f, inUseRowAlpha = 0.3f;

    // 행 배경: 고른 행 = 강조색, 쓰이고 있는 행(inUse: 열려 있는 프리셋, 선택한 블록의 파일) = 흐린 강조색,
    // 홀수 행은 살짝 밝게, 아래 구분선
    inline void drawRowBackground (juce::Graphics& g, const juce::Component& owner, int row, int width, int height,
                                   bool selected, bool inUse = false)
    {
        if (selected)
            g.fillAll (owner.findColour (juce::TextEditor::highlightColourId).withAlpha (selectedRowAlpha));
        else if (inUse)
            g.fillAll (owner.findColour (juce::TextEditor::highlightColourId).withAlpha (inUseRowAlpha));
        else if (row % 2 != 0)
            g.fillAll (tableRowStripe);

        g.setColour (tableRowLine);
        g.drawHorizontalLine (height - 1, 0.0f, (float) width);
    }

    // 칸 글자: 왼쪽 정렬, 좌우 6 px, 넘치면 말줄임 (찌그러뜨리지 않는다).
    // bold = 지금 쓰이고 있는 행 (열려 있는 프리셋, 선택한 블록의 파일). 바탕도 흐린 강조색 (drawRowBackground)
    inline void drawRowText (juce::Graphics& g, const juce::Component& owner, const juce::String& text, int width, int height,
                             bool selected, bool bold = false)
    {
        g.setColour (selected ? owner.findColour (juce::TextEditor::highlightedTextColourId)
                              : owner.findColour (juce::ListBox::textColourId));
        g.setFont (bold ? juce::FontOptions (tableRowSize, juce::Font::bold) : juce::FontOptions (tableRowSize));
        g.drawText (text, 6, 0, juce::jmax (0, width - 12), height, juce::Justification::centredLeft, true);
    }

    // 칸 오른쪽 경계선. 마지막 열에는 그리지 않는다 (머리글처럼 스크롤바와 이어져 보이게)
    inline void drawColumnLine (juce::Graphics& g, const juce::TableHeaderComponent& header, int columnId, int width, int height)
    {
        if (columnId != header.getColumnIdOfIndex (header.getNumColumns (true) - 1, true))
        {
            g.setColour (tableColumnLine);
            g.drawVerticalLine (width - 1, 0.0f, (float) height);
        }
    }

    // 머리글: LookAndFeel_V3::drawTableHeaderBackground 와 같고, 마지막 열의 오른쪽 경계선만 그리지 않아
    // 스크롤바 위 머리글 빈칸과 이어져 보이게 한다
    struct HeaderLookAndFeel final : juce::LookAndFeel_V4
    {
        void drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& header) override
        {
            auto r = header.getLocalBounds();
            const auto outlineColour = header.findColour (juce::TableHeaderComponent::outlineColourId);

            g.setColour (outlineColour);
            g.fillRect (r.removeFromBottom (1));

            g.setColour (header.findColour (juce::TableHeaderComponent::backgroundColourId));
            g.fillRect (r);

            g.setColour (outlineColour);

            for (int i = header.getNumColumns (true) - 1; --i >= 0;)
                g.fillRect (header.getColumnPosition (i).removeFromRight (1));
        }

        // 머리줄 글자: LookAndFeel_V2::drawTableHeaderColumn 과 같고, 글자 크기만 고정 (높이로 계산하지 않는다)
        void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& header, const juce::String& columnName, int,
                                    int width, int height, bool isMouseOver, bool isMouseDown, int columnFlags) override
        {
            const auto highlightColour = header.findColour (juce::TableHeaderComponent::highlightColourId);

            if (isMouseDown)
                g.fillAll (highlightColour);
            else if (isMouseOver)
                g.fillAll (highlightColour.withMultipliedAlpha (0.625f));

            juce::Rectangle<int> area (width, height);
            area.reduce (4, 0);

            if ((columnFlags & (juce::TableHeaderComponent::sortedForwards | juce::TableHeaderComponent::sortedBackwards)) != 0)
            {
                juce::Path sortArrow;
                sortArrow.addTriangle (0.0f, 0.0f,
                                       0.5f, (columnFlags & juce::TableHeaderComponent::sortedForwards) != 0 ? -0.8f : 0.8f,
                                       1.0f, 0.0f);

                g.setColour (tableSortArrow);
                g.fillPath (sortArrow, sortArrow.getTransformToScaleToFit (area.removeFromRight (height / 2).reduced (2).toFloat(), true));
            }

            g.setColour (header.findColour (juce::TableHeaderComponent::textColourId));
            g.setFont (juce::FontOptions (tableHeaderSize, juce::Font::bold));
            g.drawFittedText (columnName, area, juce::Justification::centredLeft, 1);
        }
    };

    // 검색: 공백으로 나눈 단어마다 어느 한 열에라도 들어 있으면 true (대소문자 무시). 단어가 없으면 true
    template <typename TextOf>
    bool matchesSearch (const juce::StringArray& words, const juce::Array<int>& columnIds, TextOf textOf)
    {
        return std::all_of (words.begin(), words.end(), [&] (const juce::String& word)
        {
            return std::any_of (columnIds.begin(), columnIds.end(),
                                [&] (int id) { return textOf (id).containsIgnoreCase (word); });
        });
    }
}

namespace ar::table
{
    // 검색 대상 = 표의 열 전부 (숨긴 열 포함)
    inline juce::Array<int> allColumnIds (const juce::TableHeaderComponent& header)
    {
        juce::Array<int> ids;

        for (int i = 0; i < header.getNumColumns (false); ++i)
            ids.add (header.getColumnIdOfIndex (i, false));

        return ids;
    }
}

namespace ar
{
    // 표(TableListBox) 행의 마우스 규칙. JUCE 의 행은 어느 버튼으로 눌러도 선택하므로, 칸마다 투명한 Cell 을 얹어 클릭을 대신 받는다.
    //  - 왼쪽 클릭: 행 선택 / 왼쪽 더블클릭: onDoubleClick
    //  - 오른쪽·가운데 클릭: 무반응 (컨텍스트 메뉴 없음)
    //  - 왼쪽으로 누른 채 끌기: dragDescription 이 있으면 끌어 놓기 시작
    // 사용: 모델의 refreshComponentForCell 에서 refreshCell 을 그대로 돌려준다. 칸 그림은 모델의 paintCell 을 Cell 이 대신 부른다
    //      (JUCE 는 커스텀 컴포넌트가 있는 칸을 직접 그리지 않는다). 행 배경(paintRowBackground)은 JUCE 가 그대로 그린다
    class TableRowMouse
    {
    public:
        std::function<void (int row)> onDoubleClick;

        // 왼쪽으로 누른 채 끌면 끌어 놓기를 시작한다 (부모 중 DragAndDropContainer 가 있어야 한다).
        // dragDescription 이 void 를 돌려주면 끌지 않는다. dragImage 는 커서 가운데에 붙는 그림
        std::function<juce::var (int row)> dragDescription;
        std::function<juce::Image (int row)> dragImage;

        juce::Component* refreshCell (int row, int columnId, juce::Component* existing)
        {
            auto* cell = dynamic_cast<Cell*> (existing);

            if (cell == nullptr)
            {
                delete existing;
                cell = new Cell (*this);
            }

            cell->row = row;
            cell->columnId = columnId;
            cell->repaint();
            return cell;
        }

    private:
        struct Cell final : public juce::Component
        {
            explicit Cell (TableRowMouse& o) : owner (o) {}

            juce::TableListBox* table() const { return findParentComponentOfClass<juce::TableListBox>(); }

            void paint (juce::Graphics& g) override
            {
                if (auto* t = table())
                    if (auto* model = t->getTableListBoxModel())
                        model->paintCell (g, row, columnId, getWidth(), getHeight(), t->isRowSelected (row));
            }

            // 여러 행을 고른 표: 이미 고른 행을 누르면 뗄 때 정한다 (ListBox 기본 행과 같다. 누르는 순간엔 고른 행들이 그대로)
            void mouseDown (const juce::MouseEvent& e) override
            {
                selectOnMouseUp = false;

                if (auto* t = table(); t != nullptr && isLeftClick (e))
                {
                    if (t->isRowSelected (row) && (t->getNumSelectedRows() > 1 || e.mods.isCommandDown()))
                        selectOnMouseUp = true;
                    else
                        owner.clicked (*t, row, e);
                }
            }

            void mouseUp (const juce::MouseEvent& e) override
            {
                if (auto* t = table(); t != nullptr && selectOnMouseUp && ! e.mouseWasDraggedSinceMouseDown())
                    t->selectRowsBasedOnModifierKeys (row, e.mods, true);

                selectOnMouseUp = false;
            }

            void mouseDoubleClick (const juce::MouseEvent& e) override
            {
                if (isLeftClick (e) && owner.onDoubleClick != nullptr)
                    owner.onDoubleClick (row);
            }

            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (! isLeftClick (e) || owner.dragDescription == nullptr || e.getDistanceFromDragStart() < dragStartDistance)
                    return;

                auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
                if (container == nullptr || container->isDragAndDropActive())
                    return;

                const auto description = owner.dragDescription (row);
                if (description.isVoid())
                    return;

                const auto image = owner.dragImage != nullptr ? owner.dragImage (row) : juce::Image();
                const juce::Point<int> centre (-image.getWidth() / 2, -image.getHeight() / 2);
                container->startDragging (description, this, juce::ScaledImage (image), false, &centre);
            }

            static constexpr int dragStartDistance = 4;   // 이만큼 움직여야 끌기 (클릭·더블클릭과 구분)

            TableRowMouse& owner;
            int row = -1, columnId = 0;
            bool selectOnMouseUp = false;
        };

        void clicked (juce::TableListBox& table, int row, const juce::MouseEvent& e)
        {
            if (isLeftClick (e))
                table.selectRowsBasedOnModifierKeys (row, e.mods, false);
        }
    };
}
