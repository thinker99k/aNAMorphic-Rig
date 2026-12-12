#pragma once

#include "model/Model.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/edit/Table.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace ar
{
    // Preset Browser 모달: 메모리의 프리셋 목록 (Model::getPresets).
    //  - 열 = 이름 / Character / Instrument. 모두 정렬할 수 있고, 열 때마다 이름순 (정렬·열 폭은 기억하지 않는다)
    //  - 클릭 = 행 고르기 (강조 바탕. Shift = 이어서 여러 행, Cmd(macOS) / Ctrl = 하나씩 더하거나 빼기), 더블클릭 = 그 프리셋을 연다 (모달은 열린 채). 열려 있는 프리셋의 행은 굵은 글씨.
    //    열 때는 열려 있는 프리셋의 행이 골라져 있다
    //  - 목록 오른쪽 버튼 줄 (Selector 버튼 줄과 같은 순서): 검색 / Folder / 한 칸 띄고 / Refresh / 한 칸 띄고 / Delete... / 맨 아래 Close
    //      검색: Selector 검색과 같다 (공백으로 나눈 단어를 모두 포함하는 행, 대소문자 무시, Esc = 지우기)
    //      Folder: preset/ 를 OS 파일 관리자로 연다
    //      Refresh: preset/ 를 디스크에서 다시 읽는다
    //      Delete...: 고른 프리셋 전부를 휴지통으로, 경고 한 번
    //  - [Close] 로만 닫는다. 창 닫기(X)와 ESC 는 없다
    // 저장 안 한 편집이 있으면 이 모달을 띄우기 전에 MainView 가 Save / Ignore / Cancel 을 묻는다 (여기서는 늘 깨끗하다)
    class PresetBrowserModal final : public juce::Component,
                                private juce::TableListBoxModel,
                                private juce::ChangeListener
    {
    public:
        explicit PresetBrowserModal (Model& model);
        ~PresetBrowserModal() override;

        static void show (Model& model, juce::Component* parent);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        enum Column { nameColumn = 1, characterColumn, instrumentColumn };

        struct Row
        {
            juce::String name, character, instrument;

            const juce::String& get (int columnId) const;
        };

        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void rebuild();        // 모델의 목록 -> allRows (정렬) -> rows (검색) -> 고른 행들 되살리기
        void applyFilter();
        void deleteSelected();

        int getNumRows() override { return (int) rows.size(); }
        void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
        void paintCell (juce::Graphics&, int row, int columnId, int width, int height, bool selected) override;
        juce::Component* refreshComponentForCell (int row, int columnId, bool, juce::Component* existing) override
            { return rowMouse.refreshCell (row, columnId, existing); }
        void sortOrderChanged (int, bool) override { rebuild(); }
        void selectedRowsChanged (int lastRowSelected) override;

        Model& model;
        style::table::HeaderLookAndFeel headerLookAndFeel;   // 표보다 먼저 선언: 표가 먼저 소멸한다
        TableRowMouse rowMouse;
        juce::TableListBox list;
        LeftClickOnly<juce::TextEditor> searchBox;
        LeftClickOnly<juce::TextButton> folderButton { "Folder" }, refreshButton { "Refresh" }, deleteButton { "Delete..." }, closeButton { "Close" };

        std::vector<Row> allRows, rows;
        juce::StringArray searchWords;
        juce::StringArray selectedNames;   // 고른 행들의 프리셋 (목록 순서). 목록을 다시 만들어도 유지
        bool restoringSelection = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBrowserModal)
    };
}
