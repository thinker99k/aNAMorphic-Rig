#include "PresetBrowserModal.h"

#include "AppPaths.h"
#include "ui/MainView.h"
#include "ui/parts/Grid.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        // 오른쪽 버튼 줄은 Selector 의 버튼 줄과 같은 폭·높이·간격 (Selector 는 메인 창 폭 그대로)
        const int buttonWidth = bottomBarCell ({ 0, 0, MainView::minWidth - 2 * bottomBarGap, 1 },
                                               (float) bottomBarCells - style::table::sideColumnCells,
                                               style::table::sideColumnCells).getWidth();
        constexpr int buttonHeight = style::table::buttonHeight, columnGap = bottomBarGap;
    }

    const juce::String& PresetBrowserModal::Row::get (int columnId) const
    {
        switch (columnId)
        {
            case characterColumn:   return character;
            case instrumentColumn:  return instrument;
            default:                return name;
        }
    }

    PresetBrowserModal::PresetBrowserModal (Model& m) : model (m)
    {
        // Selector 의 표와 같은 모양 (머리글도 왼쪽 클릭만)
        list.setHeader (std::make_unique<LeftClickOnly<juce::TableHeaderComponent>>());
        list.getHeader().setStretchToFitActive (true);
        list.getHeader().setLookAndFeel (&headerLookAndFeel);
        list.setRowHeight (style::table::rowHeight);
        list.setOutlineThickness (1);
        list.setMultipleSelectionEnabled (true);   // Shift = 이어서, Cmd / Ctrl = 하나씩 (여러 개를 한 번에 지운다)

        // 열 폭 비율 3 : 1 : 1
        const int flags = juce::TableHeaderComponent::visible | juce::TableHeaderComponent::resizable | juce::TableHeaderComponent::sortable;
        list.getHeader().addColumn ("Name", nameColumn, 480, 60, -1, flags);
        list.getHeader().addColumn ("Character", characterColumn, 160, 60, -1, flags);
        list.getHeader().addColumn ("Instrument", instrumentColumn, 160, 60, -1, flags);
        list.getHeader().setSortColumnId (nameColumn, true);   // 열 때마다 이름순
        list.setModel (this);
        addAndMakeVisible (list);

        rowMouse.onDoubleClick = [this] (int row)
        {
            if (juce::isPositiveAndBelow (row, (int) rows.size()))
                model.loadPreset (rows[(size_t) row].name);   // 모달은 열린 채 (변경 알림으로 그 행이 굵어진다)
        };

        searchBox.setMultiLine (false);
        searchBox.setTextToShowWhenEmpty ("Search", findColour (juce::TextEditor::textColourId).withAlpha (style::dimAlpha));
        searchBox.setPopupMenuEnabled (false);
        searchBox.setFont (juce::FontOptions (style::searchBoxTextSize));
        searchBox.onTextChange = [this]
        {
            searchWords = juce::StringArray::fromTokens (searchBox.getText(), false);
            searchWords.removeEmptyStrings();
            applyFilter();
        };
        // Esc: 검색어를 지우고 검색창에서 빠져나온다
        searchBox.onEscapeKey = [this]
        {
            searchBox.setText ({}, true);
            searchBox.giveAwayKeyboardFocus();
        };
        addAndMakeVisible (searchBox);

        // 프리셋 폴더를 OS 파일 관리자로 연다 (Selector Folder 와 같다: 안 떠도 경고 없음)
        folderButton.onClick = [] { paths::presetDir().startAsProcess(); };
        refreshButton.onClick = [this]
        {
            model.refreshPreset();   // 작업본은 그대로 (변경 알림으로 목록을 다시 만든다)
            showNotice (*this, "Preset Refresh", "Presets refreshed.");
        };
        deleteButton.onClick = [this] { deleteSelected(); };
        closeButton.onClick = [this] { ModalWindow::close (*this); };

        for (auto* b : { &folderButton, &refreshButton, &deleteButton, &closeButton })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        if (! model.isBuiltInPreset())
            selectedNames.add (model.getPresetName());

        model.addChangeListener (this);
        rebuild();
        setSize (640, 480);
    }

    PresetBrowserModal::~PresetBrowserModal()
    {
        model.removeChangeListener (this);
        list.setModel (nullptr);
    }

    void PresetBrowserModal::show (Model& model, juce::Component* parent)
    {
        auto content = std::make_unique<PresetBrowserModal> (model);
        auto& closeButton = content->closeButton;
        ModalWindow::show ("Preset Browser", std::move (content), parent, closeButton, true);   // X / Esc 로도 닫힌다 (튜너처럼)
    }

    void PresetBrowserModal::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        rebuild();   // 프리셋을 열었다 / 지웠다 / 목록을 다시 읽었다
    }

    // 메모리의 목록만 본다 (디스크 읽기 없음). 이름순은 ◀ ▶ 와 같은 순서 (PresetLibrary::NameLess)
    void PresetBrowserModal::rebuild()
    {
        allRows.clear();

        for (const auto& [name, entry] : model.getPresets().all())
            allRows.push_back ({ name, PresetLibrary::characterOf (entry.json), PresetLibrary::instrumentOf (entry.json) });

        const int column = list.getHeader().getSortColumnId();
        const bool forwards = list.getHeader().isSortedForwards();

        // allRows 는 이미 이름순. 다른 열은 그 열로 나누고 같으면 이름순
        if (column != nameColumn)
            std::stable_sort (allRows.begin(), allRows.end(), [column, forwards] (const Row& a, const Row& b)
            {
                const int c = a.get (column).compareNatural (b.get (column));
                return forwards ? c < 0 : c > 0;
            });
        else if (! forwards)
            std::reverse (allRows.begin(), allRows.end());

        applyFilter();
    }

    void PresetBrowserModal::applyFilter()
    {
        const auto columnIds = table::allColumnIds (list.getHeader());
        rows.clear();

        for (const auto& row : allRows)
            if (style::table::matchesSearch (searchWords, columnIds, [&row] (int id) -> const juce::String& { return row.get (id); }))
                rows.push_back (row);

        // 행이 줄면 ListBox 가 남은 행 번호로 고른 행을 스스로 고쳐 알린다 (지운 프리셋 자리의 다른 프리셋이 골라진다).
        // 그 알림은 받지 않고 아래에서 이름으로 되살린다
        restoringSelection = true;
        list.updateContent();
        list.resized();   // 행 수에 따라 스크롤바가 바뀌므로 열 폭을 다시 맞춘다

        // 고른 행들을 되살린다 (지워졌거나 검색에 걸러진 것은 빠진다)
        juce::SparseSet<int> selected;
        juce::StringArray kept;

        for (size_t i = 0; i < rows.size(); ++i)
            if (selectedNames.contains (rows[i].name, true))
            {
                selected.addRange ({ (int) i, (int) i + 1 });
                kept.add (rows[i].name);
            }

        selectedNames = kept;

        list.setSelectedRows (selected, juce::dontSendNotification);
        restoringSelection = false;

        deleteButton.setEnabled (! selectedNames.isEmpty());
        list.repaint();
    }

    void PresetBrowserModal::selectedRowsChanged (int)
    {
        if (restoringSelection)
            return;

        selectedNames.clear();
        const auto selected = list.getSelectedRows();

        for (int i = 0; i < selected.size(); ++i)
            if (juce::isPositiveAndBelow (selected[i], (int) rows.size()))
                selectedNames.add (rows[(size_t) selected[i]].name);

        deleteButton.setEnabled (! selectedNames.isEmpty());
    }

    // 프리셋 파일이 사라지므로 경고를 한 번 띄운다. 되돌리기(Undo)는 없다 (휴지통에서 꺼낼 수 있다)
    void PresetBrowserModal::deleteSelected()
    {
        if (selectedNames.isEmpty())
            return;

        // 열려 있는 프리셋은 맨 나중에 지운다: 먼저 지우면 곧 지울 이웃을 열었다 또 지우게 된다
        auto names = selectedNames;

        if (! model.isBuiltInPreset())
            if (const int open = names.indexOf (model.getPresetName(), true); open >= 0)
                names.move (open, -1);

        const auto question = names.size() == 1
            ? "Delete preset \"" + names[0] + "\"?\n\nIts file is moved to the trash."
            : "Delete " + juce::String (names.size()) + " presets?\n\nTheir files are moved to the trash.";

        juce::Component::SafePointer<PresetBrowserModal> safeThis (this);

        showAlert (*this, "Delete Preset", question,
                   { { "Delete", 1 }, { "Cancel", 0 } },
                   [safeThis, names] (int result)
                   {
                       if (safeThis == nullptr || result != 1)
                           return;

                       juce::StringArray failed;

                       for (const auto& name : names)
                           if (! safeThis->model.deletePreset (name))
                               failed.add (name);

                       if (failed.size() == 1)
                           showAlert (*safeThis, "Could not delete file",
                                      "Preset \"" + failed[0] + "\" could not be moved to the trash.",
                                      { { "OK", 0 } });
                       else if (failed.size() > 1)
                           showAlert (*safeThis, "Could not delete file",
                                      juce::String (failed.size()) + " presets could not be moved to the trash.",
                                      { { "OK", 0 } });
                   });
    }

    void PresetBrowserModal::paintRowBackground (juce::Graphics& g, int row, int width, int height, bool selected)
    {
        const bool open = juce::isPositiveAndBelow (row, (int) rows.size()) && ! model.isBuiltInPreset()
                          && rows[(size_t) row].name.equalsIgnoreCase (model.getPresetName());

        style::table::drawRowBackground (g, *this, row, width, height, selected, open);
    }

    void PresetBrowserModal::paintCell (juce::Graphics& g, int row, int columnId, int width, int height, bool selected)
    {
        if (! juce::isPositiveAndBelow (row, (int) rows.size()))
            return;

        // 열려 있는 프리셋의 행은 굵게 (내장 프리셋은 목록에 없다)
        const auto& r = rows[(size_t) row];
        const bool open = ! model.isBuiltInPreset() && r.name.equalsIgnoreCase (model.getPresetName());

        style::table::drawRowText (g, *this, r.get (columnId), width, height, selected, open);
        style::table::drawColumnLine (g, list.getHeader(), columnId, width, height);
    }

    void PresetBrowserModal::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    }

    // [목록] 8 [버튼 줄 90: 검색 / Folder / 한 칸 띄고 / Refresh / 한 칸 띄고 / Delete... / ... / 맨 아래 Close]
    void PresetBrowserModal::resized()
    {
        auto area = getLocalBounds().reduced (16);

        auto buttons = area.removeFromRight (buttonWidth);
        area.removeFromRight (columnGap);
        searchBox.setBounds (buttons.removeFromTop (buttonHeight));
        folderButton.setBounds (buttons.removeFromTop (buttonHeight));
        buttons.removeFromTop (buttonHeight);
        refreshButton.setBounds (buttons.removeFromTop (buttonHeight));
        buttons.removeFromTop (buttonHeight);
        deleteButton.setBounds (buttons.removeFromTop (buttonHeight));
        closeButton.setBounds (buttons.removeFromBottom (buttonHeight));

        // 검색칸 글자는 같은 줄 버튼 글자와 같은 글꼴 (버튼 높이로 정해진다)
        searchBox.applyFontToAllText (getLookAndFeel().getTextButtonFont (folderButton, buttonHeight));

        list.setBounds (area);
        list.scrollToEnsureRowIsOnscreen (list.getSelectedRow (0));   // 열 때 고른 행(열려 있는 프리셋)이 보이게
    }
}
