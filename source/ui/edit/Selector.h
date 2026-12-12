#pragma once

#include "library/NamMetadata.h"
#include "model/Model.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/Block.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/edit/Table.h"

#include <optional>

namespace ar
{
    // Selector (화면 중간). 모든 블록이 함께 쓰며, 선택된 블록에 내장 블록이나 파일을 지정한다.
    //   14칸 격자 (bottomBarCell): 카테고리 열 [0] : 그 카테고리의 목록 [1 ~ 12] : 버튼 줄 [13] = 1 : 12 : 1
    //   네 목록 모두 같은 모양의 표 (머리글 + 같은 행 높이와 색). 머리글 높이가 같아 왼쪽과 오른쪽의 윗선이 맞는다
    //   - 더블클릭해야 블록에 지정된다. 탭 클릭/클릭/방향키는 둘러보기(강조)만
    //   - 항목을 끌어 Map 에 놓으면 추가 / 교체 / 병렬 (Map 이 놓은 자리로 판단)
    //   - 왼쪽 열 아래 검색창: 현재 카테고리만, 공백으로 나눈 단어를 모두 포함하는 행 (대소문자 무시).
    //     검색은 한 블록의 한 카테고리 안에서만: 카테고리 변경(탭 클릭, 다른 카테고리 블록 선택), 다른 블록 선택,
    //     합류 버튼 선택, 프리셋 전환, Refresh 면 검색어를 지운다. 씬 전환은 같은 블록이라 유지
    //   - 파일 카테고리(NAM / IR) : ~/Documents/aNAMorphic-Rig/nam (*.nam) 또는 ir (*.wav) 의 파일 표
    //       - 폴더 스캔은 refreshLibrary() 에서만 한다 (생성 시 한 번, Refresh 버튼). 하위 폴더까지 보고 심볼릭 링크는 따라가지 않는다.
    //         모델 변경 알림 때는 캐시에서 목록만 다시 고른다
    //       - 드롭 가져오기는 저장한 파일만 읽어 캐시에 넣고(addFiles) 검색어만 지운다 (탭·강조는 그대로)
    //       - NAM / IR 표를 따로 두어 열 폭과 정렬 상태를 각자 유지한다 (메모리에만, 다시 켜면 기본값)
    //   - 파일 없는 카테고리(Built-in 등) : 내장 블록 목록. 새 카테고리는 categories 에 탭 이름과 내장 블록 목록만 추가하면 된다
    //   - 클릭한 행 = 강조 바탕 (둘러보기), 선택한 블록이 지금 쓰는 파일 / 내장 블록의 행 = 굵은 글씨
    //   - 선택된 블록이 없어도 끌어올 라이브러리로 활성 (둘러보던 탭과 강조 유지, 더블클릭은 무동작). 합류 버튼을 고른 동안만 비활성
    //   - 오른쪽 끝 버튼 줄 (EditFootBar Live 칸과 같은 가로 자리): 행 컨텍스트 메뉴 대신. 위에서부터 검색 / Folder / 한 칸 띄고 / Refresh
    //       Folder: 보고 있는 카테고리의 폴더 (nam/ 또는 ir/) 를 OS 파일 관리자로 연다 (Selector 와 같이 비활성, Built-in 에서도 비활성)
    //       Refresh: nam / ir 을 디스크에서 다시 읽는다 (onRefresh. 늘 활성)
    class Selector final : public juce::Component,
                              private juce::ChangeListener,
                              private juce::TableListBoxModel
    {
    public:
        explicit Selector (Model& model);
        ~Selector() override;

        // 편집 화면이 숨겨진 동안(Live 모드) 변경 알림으로 목록을 다시 고르지 않는다. 다시 켜면 한 번 맞춘다
        void setUpdatesPaused (bool paused);

        std::function<void()> onRefresh;   // Refresh 버튼

        void refreshLibrary();   // NAM / IR 전체를 다시 스캔 (생성할 때, Refresh)
        void addFiles (const juce::Array<juce::File>& files);   // 드롭 가져오기: 저장한 파일만 읽어 넣고 검색어를 지운다

        // 화면이 직접 가진 값 (Processor::viewState):
        //   { "category": 보고 있는 탭 이름, "search": 검색어, "follow": 선택 블록을 따라가던 중인지,
        //     "highlight": 강조한 행 (파일 = 뿌리 기준 path, 내장 블록 = 종류 이름), "scroll": 보이는 목록의 세로 스크롤 (px),
        //     "nam" / "ir": 그 표의 머리글 (열 폭·정렬·숨긴 열, TableHeaderComponent::toString) }
        juce::var getViewState() const;
        void setViewState (const juce::var&);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        enum Column { nameColumn = 1, gearModelColumn, gearTypeColumn, toneColumn, modeledByColumn };

        struct Entry
        {
            juce::File file;
            juce::String displayName;   // NAM 은 metadata.name, 없으면 파일명
            juce::String gearModel, gearType, tone, modeledBy;

            const juce::String& get (int columnId) const;
        };

        // 파일 없는 카테고리의 목록 한 줄 (더블클릭하면 블록이 이 종류가 된다)
        struct BuiltIn
        {
            juce::String name;
            BlockType type;
        };

        struct Category
        {
            juce::String name;
            bool usesFiles;                 // true 면 fileType 의 파일 표, false 면 builtIns 목록
            BlockType fileType;
            std::vector<BuiltIn> builtIns;
        };

        struct Highlight
        {
            juce::File file;
            std::optional<BlockType> builtIn;   // None(Empty)도 선택할 수 있으므로 선택 없음과 구별한다
        };

        static Entry makeEntry (const juce::File& file, bool readMetadata);

        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void updateFromModel();
        void showCategory (bool resetHighlight);
        void updateFolderButton();
        Highlight currentHighlight() const;
        void restoreHighlight (const Highlight&);
        void applyFilter (const Highlight&);
        void clearSearch();
        int categoryFor (BlockType type) const;
        const Category& shownCategory() const { return categories[(size_t) shownCategoryIndex]; }

        // TableListBoxModel (NAM / IR 표)
        int getNumRows() override;
        void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
        void paintCell (juce::Graphics&, int row, int columnId, int width, int height, bool selected) override;
        juce::Component* refreshComponentForCell (int row, int columnId, bool, juce::Component* existing) override
            { return fileRowMouse.refreshCell (row, columnId, existing); }
        void sortOrderChanged (int columnId, bool isForwards) override;
        void assignFile (int row);   // 파일 표 더블클릭
        void sortRows();
        void showFileNotFound (const juce::File& file);

        // 내장 블록 목록 (getNumRows 가 파일 표 모델과 겹치므로 따로 둔다). 열 하나 (Name)
        struct BuiltInListModel final : juce::TableListBoxModel
        {
            explicit BuiltInListModel (Selector& e) : owner (e) {}

            int getNumRows() override;
            void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
            void paintCell (juce::Graphics&, int row, int columnId, int width, int height, bool selected) override;
            juce::Component* refreshComponentForCell (int row, int columnId, bool, juce::Component* existing) override
                { return owner.builtInRowMouse.refreshCell (row, columnId, existing); }

            Selector& owner;
        };

        // 카테고리 목록 (왼쪽, 열 하나 = Category, 넘치면 스크롤). 클릭/방향키는 둘러보기만, 더블클릭 동작 없음
        struct CategoryListModel final : juce::TableListBoxModel
        {
            explicit CategoryListModel (Selector& e) : owner (e) {}

            int getNumRows() override;
            void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
            void paintCell (juce::Graphics&, int row, int columnId, int width, int height, bool selected) override;
            void selectedRowsChanged (int lastRowSelected) override;
            juce::Component* refreshComponentForCell (int row, int columnId, bool, juce::Component* existing) override
                { return owner.categoryRowMouse.refreshCell (row, columnId, existing); }

            Selector& owner;
        };

        static constexpr int rowHeight = style::table::rowHeight;
        void drawRowBackground (juce::Graphics&, int row, int width, int height, bool selected, bool inUse = false) const;   // 네 표 공통 행 배경
        void paintRowText (juce::Graphics&, const juce::String& text, int width, int height, bool selected, bool bold = false) const;   // 네 표 공통 칸 글자

        juce::TableListBox& activeList() { return shownCategory().fileType == BlockType::Ir ? irList : namList; }
        const juce::TableListBox& activeList() const { return shownCategory().fileType == BlockType::Ir ? irList : namList; }
        juce::TableListBox& shownList() { return shownCategory().usesFiles ? activeList() : builtInList; }
        const juce::TableListBox& shownList() const { return shownCategory().usesFiles ? activeList() : builtInList; }

        Model& model;

        style::table::HeaderLookAndFeel headerLookAndFeel;   // 표보다 먼저 선언: 표가 먼저 소멸한다

        // 표 행의 마우스 규칙 (Table.h). 컨텍스트 메뉴 없음 (모바일 대비, 할 일은 오른쪽 버튼 줄)
        TableRowMouse categoryRowMouse, fileRowMouse, builtInRowMouse;   // 파일 표는 NAM / IR 이 같은 모델이라 하나를 같이 쓴다

        std::vector<Category> categories;
        CategoryListModel categoryListModel { *this };
        juce::TableListBox categoryList;           // 행 = categories 와 같은 순서
        juce::TableListBox namList, irList;
        BuiltInListModel builtInListModel { *this };
        juce::TableListBox builtInList;
        LeftClickOnly<juce::TextEditor> searchBox;
        LeftClickOnly<juce::TextButton> openFolderButton { "Folder" };    // 보고 있는 카테고리의 폴더를 파일 관리자로 연다
        LeftClickOnly<juce::TextButton> refreshButton { "Refresh" };      // 오른쪽 버튼 줄 (행 메뉴 대신)

        std::vector<Entry> namEntries, irEntries;   // refreshLibrary() 의 스캔 결과 (+ addFiles() 로 가져온 파일)
        Entry outsideEntry;                         // 폴더 밖의 현재 파일 (메타데이터를 매번 읽지 않도록 보관)

        std::vector<Entry> allRows;                 // 현재 카테고리의 전체 파일 목록 (정렬된 상태)
        std::vector<Entry> rows;                    // allRows 에서 검색어로 거른 목록 (순서 유지)
        std::vector<BuiltIn> builtInRows;
        juce::StringArray searchWords;              // 검색어가 바뀔 때 한 번만 나눈다

        // 둘러보는 탭과 강조를 선택 블록으로 되돌리는 건 선택 블록이나 그 종류/파일이 바뀌었을 때만
        int shownCategoryIndex = 0;
        juce::uint64 shownSlotId = 0;
        BlockType shownType = BlockType::None;
        juce::File shownFile;

        bool updatesPaused = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Selector)
    };
}
