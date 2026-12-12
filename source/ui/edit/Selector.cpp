#include "Selector.h"

#include "AppPaths.h"
#include "engine/Block.h"
#include "ui/parts/Grid.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/edit/Tile.h"

namespace ar
{
    namespace
    {
        juce::String patternFor (BlockType t) { return t == BlockType::Nam ? "*.nam" : "*.wav"; }
        juce::File folderFor (BlockType t)    { return t == BlockType::Nam ? paths::namDir() : paths::irDir(); }
    }

    Selector::Selector (Model& m) : model (m)
    {
        // 카테고리 목록 순서 = 이 순서. 카테고리 추가는 여기에 한 줄 (파일 없는 카테고리는 내장 블록 목록만 채우면 된다)
        categories = {
            { "Built-in", false, BlockType::None, { { "Empty (pass-through)", BlockType::None } } },
            { "NAM",   true,  BlockType::Nam,  {} },
            { "IR",    true,  BlockType::Ir,   {} },
        };

        // 기본 열 폭 비율 (NAM 2:2:1:1:1). 사용자가 바꾼 폭은 이 표 객체에 남아 프로그램이 꺼질 때까지 유지된다
        const int columnFlags = juce::TableHeaderComponent::visible | juce::TableHeaderComponent::resizable
                              | juce::TableHeaderComponent::sortable;
        const std::tuple<Column, const char*, int> namColumns[] = {
            { nameColumn, "Name", 2 }, { gearModelColumn, "Gear Model", 2 }, { gearTypeColumn, "Gear Type", 1 },
            { toneColumn, "Tone", 1 }, { modeledByColumn, "Modeled By", 1 },
        };

        // 네 표 공통: 머리글(정렬, 열 폭, 열 숨기기 메뉴)도 왼쪽 클릭만 (마우스 규칙), 같은 머리글 모양, 행 높이, 테두리
        for (auto* list : { &categoryList, &namList, &irList, &builtInList })
        {
            list->setHeader (std::make_unique<LeftClickOnly<juce::TableHeaderComponent>>());
            list->getHeader().setStretchToFitActive (true);
            list->getHeader().setLookAndFeel (&headerLookAndFeel);
            list->setRowHeight (rowHeight);
            list->setOutlineThickness (1);
        }

        // 카테고리 목록: 둘러보기만 (블록 지정은 오른쪽 목록에서 더블클릭할 때). 열 하나라 폭 조절, 정렬 없음
        categoryList.getHeader().addColumn ("Category", 1, 100, 30, -1, juce::TableHeaderComponent::visible);
        categoryList.setModel (&categoryListModel);
        addAndMakeVisible (categoryList);

        for (const auto& [id, name, ratio] : namColumns)
            namList.getHeader().addColumn (name, id, ratio * 100, 60, -1, columnFlags);

        irList.getHeader().addColumn ("Filename", nameColumn, 100, 60, -1, columnFlags);

        for (auto* list : { &namList, &irList })
        {
            list->setModel (this);
            list->getHeader().setSortColumnId (nameColumn, true);
            addChildComponent (list);
        }

        builtInList.getHeader().addColumn ("Name", 1, 100, 30, -1, juce::TableHeaderComponent::visible);
        builtInList.setModel (&builtInListModel);
        addChildComponent (builtInList);

        searchBox.setMultiLine (false);
        searchBox.setFont (juce::FontOptions (style::searchBoxTextSize));
        searchBox.setTextToShowWhenEmpty ("Search", findColour (juce::TextEditor::textColourId).withAlpha (style::dimAlpha));
        searchBox.setPopupMenuEnabled (false);
        searchBox.onTextChange = [this]
        {
            searchWords = juce::StringArray::fromTokens (searchBox.getText(), false);
            searchWords.removeEmptyStrings();
            applyFilter (currentHighlight());
        };
        // Esc: 검색어를 지우고 검색창에서 빠져나온다 (키보드 포커스를 놓아 커서가 사라진다)
        searchBox.onEscapeKey = [this]
        {
            searchBox.setText ({}, true);
            searchBox.giveAwayKeyboardFocus();
        };
        addAndMakeVisible (searchBox);

        // 보고 있는 카테고리의 폴더(nam/ 또는 ir/)를 OS 파일 관리자로 연다. 파일이 없는 카테고리(Built-in)에서는 꺼져 있다.
        // 파일 관리자가 안 뜨면 그뿐, 경고는 띄우지 않는다
        openFolderButton.setWantsKeyboardFocus (false);
        openFolderButton.onClick = [this]
        {
            if (shownCategory().usesFiles)
                (shownCategory().fileType == BlockType::Nam ? paths::namDir() : paths::irDir()).startAsProcess();
        };
        addAndMakeVisible (openFolderButton);

        // 더블클릭(왼쪽)해야 블록에 지정된다
        fileRowMouse.onDoubleClick = [this] (int row) { assignFile (row); };

        // 오른쪽 버튼 줄 (행 컨텍스트 메뉴 대신, 모바일 대비)
        refreshButton.setWantsKeyboardFocus (false);
        refreshButton.onClick = [this] { if (onRefresh) onRefresh(); };
        addAndMakeVisible (refreshButton);
        // 끌어서 Map 에 놓으면 추가 / 교체 / 병렬 (Map 이 판단). 커서에는 Map 블록과 같은 모양
        fileRowMouse.dragDescription = [this] (int row)
        {
            return juce::isPositiveAndBelow (row, (int) rows.size()) ? tile::libraryDrag (shownCategory().fileType, rows[(size_t) row].file)
                                                                    : juce::var();
        };
        fileRowMouse.dragImage = [this] (int row)
        {
            return style::tile::createImage (shownCategory().fileType, rows[(size_t) row].file.getFileNameWithoutExtension());
        };
        builtInRowMouse.dragDescription = [this] (int row)
        {
            return juce::isPositiveAndBelow (row, (int) builtInRows.size()) ? tile::libraryDrag (builtInRows[(size_t) row].type, {})
                                                                           : juce::var();
        };
        builtInRowMouse.dragImage = [this] (int row) { return style::tile::createImage (builtInRows[(size_t) row].type, {}); };

        builtInRowMouse.onDoubleClick = [this] (int row)
        {
            if (model.getSelectedSlot() != nullptr && juce::isPositiveAndBelow (row, (int) builtInRows.size()))
                model.assignBlock (model.getSelectedSlotId(), builtInRows[(size_t) row].type, {});
        };

        model.addChangeListener (this);
        refreshLibrary();
    }

    Selector::~Selector()
    {
        model.removeChangeListener (this);
        namList.setModel (nullptr);
        irList.setModel (nullptr);
        builtInList.setModel (nullptr);
        categoryList.setModel (nullptr);
    }

    void Selector::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        if (! updatesPaused)
            updateFromModel();
    }

    void Selector::setUpdatesPaused (bool paused)
    {
        if (paused == updatesPaused)
            return;

        updatesPaused = paused;

        if (! paused)
            updateFromModel();   // 숨겨진 동안 쌓인 변경을 한 번에 반영
    }

    const juce::String& Selector::Entry::get (int columnId) const
    {
        switch (columnId)
        {
            case gearModelColumn:   return gearModel;
            case gearTypeColumn:    return gearType;
            case toneColumn:        return tone;
            case modeledByColumn:   return modeledBy;
            default:                return displayName;
        }
    }

    Selector::Entry Selector::makeEntry (const juce::File& file, bool readMetadata)
    {
        NamMetadata metadata;

        if (readMetadata)
        {
            juce::String error;
            metadata = readNamMetadata (file, error).value_or (NamMetadata {});
        }

        return { file,
                 metadata.name.isNotEmpty() ? metadata.name : file.getFileName(),
                 metadata.gearModel,
                 metadata.gearType, metadata.toneType, metadata.modeledBy };
    }

    // 생성할 때와 Refresh 버튼 때 호출
    // nam/, ir/ 폴더를 하위 폴더까지 스캔하고 (심볼릭 링크는 따라가지 않는다) NAM 메타데이터를 읽어 캐시에 둔다 (디스크를 읽는 곳은 여기뿐)
    void Selector::refreshLibrary()
    {
        for (const auto type : { BlockType::Nam, BlockType::Ir })
        {
            const auto folder = folderFor (type);
            auto& entries = type == BlockType::Nam ? namEntries : irEntries;
            entries.clear();

            auto found = folder.findChildFiles (juce::File::findFiles, true, patternFor (type), juce::File::FollowSymlinks::no);
            found.sort();

            for (const auto& f : found)
                entries.push_back (makeEntry (f, type == BlockType::Nam));
        }

        outsideEntry = {};
        shownSlotId = 0;   // 목록이 바뀌었으니 강조도 다시 맞춘다
        updateFromModel();
    }

    // 드롭 가져오기가 끝난 뒤 (전체 스캔 없이 저장한 파일만 메타데이터를 읽는다). 같은 경로가 이미 있으면 그 항목을 바꾼다 (덮어쓰기).
    // 화면은 검색어만 지운다 (탭과 강조는 그대로. 방금 끌어온 파일은 사용자가 안다)
    void Selector::addFiles (const juce::Array<juce::File>& files)
    {
        if (files.isEmpty())
            return;

        for (const auto& file : files)
        {
            const bool isNam = file.hasFileExtension (".nam");
            auto& entries = isNam ? namEntries : irEntries;
            auto entry = makeEntry (file, isNam);
            const auto existing = std::find_if (entries.begin(), entries.end(), [&file] (const Entry& e) { return e.file == file; });

            if (existing != entries.end())
                *existing = std::move (entry);
            else
                entries.push_back (std::move (entry));
        }

        clearSearch();
        showCategory (false);
    }

    int Selector::categoryFor (BlockType type) const
    {
        for (size_t i = 0; i < categories.size(); ++i)
        {
            const auto& c = categories[i];

            if (c.usesFiles ? c.fileType == type
                            : std::any_of (c.builtIns.begin(), c.builtIns.end(), [type] (const BuiltIn& d) { return d.type == type; }))
                return (int) i;
        }

        return 0;
    }

    juce::var Selector::getViewState() const
    {
        const auto highlight = currentHighlight();

        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty ("category", shownCategory().name);
        obj->setProperty ("search", searchBox.getText());
        obj->setProperty ("follow", shownSlotId != 0);
        obj->setProperty ("highlight", highlight.builtIn.has_value() ? toString (*highlight.builtIn)
                                                                     : highlight.file != juce::File() ? paths::toRelative (highlight.file)
                                                                                                      : juce::String());
        obj->setProperty ("scroll", shownList().getViewport()->getViewPositionY());
        obj->setProperty ("nam", namList.getHeader().toString());
        obj->setProperty ("ir", irList.getHeader().toString());
        return juce::var (obj.release());
    }

    void Selector::setViewState (const juce::var& state)
    {
        if (state.getDynamicObject() == nullptr)
            return;

        // 머리글 먼저 (정렬이 바뀌면 목록을 다시 고른다)
        if (const auto header = state.getProperty ("nam", {}).toString(); header.isNotEmpty())
            namList.getHeader().restoreFromString (header);

        if (const auto header = state.getProperty ("ir", {}).toString(); header.isNotEmpty())
            irList.getHeader().restoreFromString (header);

        const auto name = state.getProperty ("category", {}).toString();

        for (size_t i = 0; i < categories.size(); ++i)
            if (categories[i].name == name)
                shownCategoryIndex = (int) i;

        // 선택 블록을 따라가던 중이었으면 그 블록을 이미 따라온 것으로 둔다 (updateFromModel 이 탭·강조·검색어를 블록 쪽으로 되돌리지 않게)
        const auto* slot = model.getSelectedSlot();
        const auto follow = state.getProperty ("follow", {});
        shownSlotId = slot != nullptr && follow.isBool() && (bool) follow ? slot->id : 0;
        shownType = slot != nullptr ? slot->type : BlockType::None;
        shownFile = slot != nullptr ? slot->file : juce::File();

        searchBox.setText (state.getProperty ("search", {}).toString(), false);
        searchWords = juce::StringArray::fromTokens (searchBox.getText(), false);
        searchWords.removeEmptyStrings();

        showCategory (false);

        Highlight highlight;

        if (const auto saved = state.getProperty ("highlight", {}).toString(); saved.isNotEmpty())
        {
            if (shownCategory().usesFiles)
                highlight.file = paths::fromRelative (saved);
            else
                highlight.builtIn = blockTypeFromString (saved);
        }

        restoreHighlight (highlight);

        if (const auto scroll = state.getProperty ("scroll", {}); scroll.isInt())
            shownList().getViewport()->setViewPosition (0, (int) scroll);
    }

    // 모델 변경 알림마다 호출. 둘러보던 탭은 선택 블록이나 그 종류/파일이 바뀌었을 때만 블록의 카테고리로 되돌린다
    void Selector::updateFromModel()
    {
        const auto* slot = model.getSelectedSlot();

        // 블록을 고르지 않아도 끌어올 라이브러리로 쓴다. 합류 버튼을 고른 동안만 전체(Refresh 포함)를 한 덩어리로 막는다
        // (합류는 파일과 상관없는 블록이라 라이브러리를 쓸 일이 없다). Selector 안은 모두 투명도로만 흐리게 (비활성 색 없음, 2026-12-13 Jeff).
        // Selector 자신이 아니라 안의 것마다: 자기 바탕·위 경계선까지 흐려지지 않게.
        // 버튼은 비활성(setEnabled)이면 AppLookAndFeel 이 비활성 색으로 그리므로, 누름만 막는다 (키보드 포커스는 원래 받지 않는다)
        const bool enabled = model.getSelectedParallelId() == 0;

        for (auto* c : std::initializer_list<juce::Component*> { &categoryList, &namList, &irList, &builtInList, &searchBox })
            c->setEnabled (enabled);

        for (auto* b : std::initializer_list<juce::Component*> { &openFolderButton, &refreshButton })
            b->setInterceptsMouseClicks (enabled, enabled);

        for (auto* c : std::initializer_list<juce::Component*> { &categoryList, &namList, &irList, &builtInList, &searchBox,
                                                                  &openFolderButton, &refreshButton })
            c->setAlpha (enabled ? 1.0f : style::dimAlpha);

        updateFolderButton();

        // 고른 블록이 없으면(미선택, 합류 버튼, 빈 프리셋) 둘러보던 탭과 강조는 그대로 두고 검색은 끝
        if (slot == nullptr)
        {
            clearSearch();
            shownSlotId = 0;
            showCategory (false);
            return;
        }

        const bool reset = slot->id != shownSlotId || slot->type != shownType || slot->file != shownFile;

        if (reset)
        {
            const int category = categoryFor (slot->type);

            // 다른 블록(프리셋 전환 포함, id 가 새로 붙는다)이거나 카테고리가 바뀌면 검색은 끝.
            // 같은 블록에 같은 카테고리 파일을 지정한 경우와 씬 전환(같은 블록)은 유지
            if (slot->id != shownSlotId || category != shownCategoryIndex)
                clearSearch();

            shownSlotId = slot->id;
            shownType = slot->type;
            shownFile = slot->file;
            shownCategoryIndex = category;
        }

        showCategory (reset);
    }

    // shownCategoryIndex 의 탭과 목록을 보여준다 (파일 표는 캐시에서 다시 고른다, 폴더 스캔 없음).
    // resetHighlight 면 강조를 선택 블록의 현재 내장 블록/파일로 (이 카테고리에 없으면 강조 없음)
    void Selector::showCategory (bool resetHighlight)
    {
        const auto* slot = model.getSelectedSlot();
        const auto& category = shownCategory();
        const bool slotInCategory = slot != nullptr && categoryFor (slot->type) == shownCategoryIndex;
        auto highlight = resetHighlight ? Highlight {} : currentHighlight();

        if (resetHighlight && slotInCategory)
        {
            if (category.usesFiles)
                highlight.file = slot->file;
            else
                highlight.builtIn = slot->type;
        }

        if (categoryList.getSelectedRow() != shownCategoryIndex)
            categoryList.selectRow (shownCategoryIndex);

        categoryList.scrollToEnsureRowIsOnscreen (shownCategoryIndex);

        namList.setVisible (category.usesFiles && category.fileType == BlockType::Nam);
        irList.setVisible (category.usesFiles && category.fileType == BlockType::Ir);
        builtInList.setVisible (! category.usesFiles);
        updateFolderButton();

        if (! category.usesFiles)
        {
            allRows.clear();
            applyFilter (highlight);
            return;
        }

        const bool isNam = category.fileType == BlockType::Nam;

        // 파일 목록: 폴더 스캔 결과 + (목록에 없으면) 현재 파일
        allRows = isNam ? namEntries : irEntries;

        if (slotInCategory && std::none_of (allRows.begin(), allRows.end(), [slot] (const Entry& entry) { return entry.file == slot->file; }))
        {
            if (outsideEntry.file != slot->file)
                outsideEntry = makeEntry (slot->file, isNam);

            allRows.push_back (outsideEntry);
        }

        sortRows();
        applyFilter (highlight);
    }

    // Folder 는 보고 있는 카테고리에 폴더가 있을 때만 보인다 (파일과 상관없는 카테고리에는 원래 없는 기능이라 숨김, 자리는 비운 채).
    // 합류 선택 중 비활성은 updateFromModel 이 Selector 전체와 같이
    void Selector::updateFolderButton()
    {
        openFolderButton.setVisible (shownCategory().usesFiles);
    }

    Selector::Highlight Selector::currentHighlight() const
    {
        Highlight highlight;

        if (shownCategory().usesFiles)
        {
            const int selected = activeList().getSelectedRow();
            if (juce::isPositiveAndBelow (selected, (int) rows.size()))
                highlight.file = rows[(size_t) selected].file;
        }
        else
        {
            const int selected = builtInList.getSelectedRow();
            if (juce::isPositiveAndBelow (selected, (int) builtInRows.size()))
                highlight.builtIn = builtInRows[(size_t) selected].type;
        }

        return highlight;
    }

    void Selector::restoreHighlight (const Highlight& highlight)
    {
        const bool usesFiles = shownCategory().usesFiles;
        auto& list = usesFiles ? activeList() : builtInList;
        int selected = -1;

        if (usesFiles && highlight.file != juce::File())
        {
            for (size_t i = 0; i < rows.size(); ++i)
                if (rows[i].file == highlight.file)
                {
                    selected = (int) i;
                    break;
                }
        }
        else if (! usesFiles && highlight.builtIn.has_value())
        {
            for (size_t i = 0; i < builtInRows.size(); ++i)
                if (builtInRows[i].type == *highlight.builtIn)
                {
                    selected = (int) i;
                    break;
                }
        }

        if (selected >= 0)
            list.selectRow (selected);
        else
            list.deselectAllRows();
    }

    // 타이핑할 때는 정렬된 메모리 목록만 거른다. 폴더/메타데이터 읽기와 모델 변경은 이 경로에 넣지 않는다
    void Selector::applyFilter (const Highlight& highlight)
    {
        if (updatesPaused)
            return;

        const auto& category = shownCategory();
        auto& list = category.usesFiles ? activeList() : builtInList;

        // 검색 대상 = 이 표의 열 전부 (숨긴 열 포함, 열을 추가하면 자동으로 포함)
        const auto columnIds = table::allColumnIds (list.getHeader());

        rows.clear();
        builtInRows.clear();

        if (category.usesFiles)
        {
            rows.reserve (allRows.size());

            for (const auto& entry : allRows)
                if (style::table::matchesSearch (searchWords, columnIds, [&entry] (int id) -> const juce::String& { return entry.get (id); }))
                    rows.push_back (entry);
        }
        else
        {
            builtInRows.reserve (category.builtIns.size());

            for (const auto& builtIn : category.builtIns)
                if (style::table::matchesSearch (searchWords, columnIds, [&builtIn] (int) -> const juce::String& { return builtIn.name; }))
                    builtInRows.push_back (builtIn);
        }

        list.updateContent();

        // 행 수에 따라 스크롤바가 바뀌므로 열 폭을 다시 맞춘다 (사용자가 바꾼 폭 비율은 유지됨)
        list.resized();
        restoreHighlight (highlight);

        list.repaint();
    }

    // 검색어를 지운다. 알림 없이 지우므로 목록은 이어서 부르는 showCategory 가 한 번만 거른다
    void Selector::clearSearch()
    {
        searchBox.setText ({}, false);
        searchWords.clear();
    }

    int Selector::getNumRows()
    {
        return (int) rows.size();
    }

    void Selector::paintRowBackground (juce::Graphics& g, int row, int width, int height, bool selected)
    {
        const auto* slot = model.getSelectedSlot();
        const bool inUse = juce::isPositiveAndBelow (row, (int) rows.size())
                           && slot != nullptr && usesFile (slot->type) && slot->file == rows[(size_t) row].file;

        drawRowBackground (g, row, width, height, selected, inUse);
    }

    void Selector::drawRowBackground (juce::Graphics& g, int row, int width, int height, bool selected, bool inUse) const
    {
        style::table::drawRowBackground (g, *this, row, width, height, selected, inUse);
    }

    int Selector::BuiltInListModel::getNumRows()
    {
        return (int) owner.builtInRows.size();
    }

    int Selector::CategoryListModel::getNumRows()
    {
        return (int) owner.categories.size();
    }

    void Selector::CategoryListModel::paintRowBackground (juce::Graphics& g, int row, int width, int height, bool selected)
    {
        owner.drawRowBackground (g, row, width, height, selected);
    }

    void Selector::CategoryListModel::paintCell (juce::Graphics& g, int row, int, int width, int height, bool selected)
    {
        if (juce::isPositiveAndBelow (row, getNumRows()))
            owner.paintRowText (g, owner.categories[(size_t) row].name, width, height, selected);
    }

    void Selector::CategoryListModel::selectedRowsChanged (int lastRowSelected)
    {
        // 행을 비우는 클릭이면 지금 카테고리 강조를 되살린다
        if (lastRowSelected < 0)
        {
            owner.categoryList.selectRow (owner.shownCategoryIndex);
            return;
        }

        if (lastRowSelected != owner.shownCategoryIndex)
        {
            owner.clearSearch();
            owner.shownCategoryIndex = lastRowSelected;
            owner.showCategory (true);
        }
    }

    void Selector::BuiltInListModel::paintRowBackground (juce::Graphics& g, int row, int width, int height, bool selected)
    {
        const auto* slot = owner.model.getSelectedSlot();
        const bool inUse = juce::isPositiveAndBelow (row, (int) owner.builtInRows.size())
                           && slot != nullptr && ! usesFile (slot->type) && slot->type == owner.builtInRows[(size_t) row].type;

        owner.drawRowBackground (g, row, width, height, selected, inUse);
    }

    void Selector::BuiltInListModel::paintCell (juce::Graphics& g, int row, int, int width, int height, bool selected)
    {
        if (juce::isPositiveAndBelow (row, (int) owner.builtInRows.size()))
        {
            // 선택한 블록이 지금 이 내장 블록이면 굵게
            const auto* slot = owner.model.getSelectedSlot();
            const bool inUse = slot != nullptr && ! usesFile (slot->type) && slot->type == owner.builtInRows[(size_t) row].type;
            owner.paintRowText (g, owner.builtInRows[(size_t) row].name, width, height, selected, inUse);
        }
    }

    void Selector::paintCell (juce::Graphics& g, int row, int columnId, int width, int height, bool selected)
    {
        if (! juce::isPositiveAndBelow (row, (int) rows.size()))
            return;

        // 선택한 블록이 지금 쓰는 파일의 행은 굵게
        const auto* slot = model.getSelectedSlot();
        const bool inUse = slot != nullptr && usesFile (slot->type) && slot->file == rows[(size_t) row].file;
        paintRowText (g, rows[(size_t) row].get (columnId), width, height, selected, inUse);

        style::table::drawColumnLine (g, activeList().getHeader(), columnId, width, height);
    }

    void Selector::paintRowText (juce::Graphics& g, const juce::String& text, int width, int height, bool selected, bool bold) const
    {
        style::table::drawRowText (g, *this, text, width, height, selected, bold);
    }

    void Selector::assignFile (int row)
    {
        if (model.getSelectedSlot() == nullptr || ! juce::isPositiveAndBelow (row, (int) rows.size()))
            return;

        const auto file = rows[(size_t) row].file;

        // 목록은 다시 스캔하지 않으므로, 그 사이 지워졌거나 옮겨진 파일일 수 있다
        if (! file.existsAsFile())
        {
            showFileNotFound (file);
            return;
        }

        // 같은 파일이어도 막지 않는다 (로딩 실패 후 다시 시도). 중복 로딩은 Model::assignBlock 이 막는다
        model.assignBlock (model.getSelectedSlotId(), shownCategory().fileType, file);
    }

    void Selector::sortOrderChanged (int, bool)
    {
        if (updatesPaused || ! shownCategory().usesFiles)
            return;

        // 정렬 상태는 보이는 표의 머리글에 있다. 정렬 후에도 같은 파일을 강조
        const auto highlight = currentHighlight();
        sortRows();
        applyFilter (highlight);
    }

    // 캐시된 목록만 정렬한다 (디스크 읽기 없음).
    // 대소문자 무시 자연 정렬, 빈 값은 방향과 관계없이 맨 아래, 같으면 파일명 순
    void Selector::sortRows()
    {
        const auto& header = activeList().getHeader();
        const int column = header.getSortColumnId();
        const bool forwards = header.isSortedForwards();

        std::stable_sort (allRows.begin(), allRows.end(), [column, forwards] (const Entry& a, const Entry& b)
        {
            const auto& keyA = a.get (column);
            const auto& keyB = b.get (column);

            if (keyA.isEmpty() != keyB.isEmpty())
                return keyB.isEmpty();

            if (const int c = keyA.compareNatural (keyB); c != 0)
                return forwards ? c < 0 : c > 0;

            if (const int c = a.file.getFileName().compareNatural (b.file.getFileName()); c != 0)
                return c < 0;

            return a.file.getFullPathName() < b.file.getFullPathName();
        });
    }

    void Selector::showFileNotFound (const juce::File& file)
    {
        // 설정창처럼 버튼으로만 닫히게: ESC 로 닫히지 않고, 닫기(X) 버튼도 없다
        showAlert (*this, "File not found",
                   file.getFullPathName() + "\n\nThe file may have been moved or deleted. "
                                            "It will disappear from the list after the library is refreshed.",
                   { { "OK", 1 } });
    }

    void Selector::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
        g.setColour (style::selectorTopLine);
        g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    }

    void Selector::resized()
    {
        // 가로는 아래 EditFootBar 와 같은 14칸 격자 (바깥 여백·칸 사이 6 px): 카테고리 열 1.5칸 : 목록 11칸 : 버튼 줄 1.5칸.
        // 세로는 위 12 (구분선 1 + 빈 공간 11), 아래 12
        constexpr int topGap = 12, bottomGap = 12;
        const auto grid = getLocalBounds().withTrimmedTop (topGap).withTrimmedBottom (bottomGap).reduced (bottomBarGap, 0);

        // 오른쪽 버튼 줄: 위에서부터 한 행 높이씩 검색 / Folder / 한 칸 띄고 / Refresh (Preset Browser 버튼 줄과 같은 순서)
        constexpr float side = style::table::sideColumnCells;
        constexpr int buttonHeight = style::table::buttonHeight;
        auto buttons = bottomBarCell (grid, (float) bottomBarCells - side, side);
        searchBox.setBounds (buttons.removeFromTop (buttonHeight));
        openFolderButton.setBounds (buttons.removeFromTop (buttonHeight));
        buttons.removeFromTop (buttonHeight);
        refreshButton.setBounds (buttons.removeFromTop (buttonHeight));

        // 왼쪽 열: 카테고리 (가운데 목록과 같은 높이)
        categoryList.setBounds (bottomBarCell (grid, 0.0f, side));
        categoryList.scrollToEnsureRowIsOnscreen (shownCategoryIndex);

        const auto area = bottomBarCell (grid, side, (float) bottomBarCells - 2.0f * side);
        namList.setBounds (area);
        irList.setBounds (area);
        builtInList.setBounds (area);
    }
}
