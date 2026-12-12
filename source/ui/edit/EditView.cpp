#include "EditView.h"

#include "ui/edit/Tile.h"
#include "ui/parts/Style.h"

namespace ar
{
    EditView::EditView (Model& m, juce::AudioDeviceManager* dm, const juce::AudioProcessor& p)
        : map (m, dm, p),
          paramBar (m),
          selector (m),
          footBar (m)
    {
        footBar.onLiveClicked = [this] { if (onLiveClicked) onLiveClicked(); };
        footBar.onTunerClicked = [this] { if (onTunerClicked) onTunerClicked(); };
        selector.onRefresh = [this] { if (onRefresh) onRefresh(); };

        // Edit Stomp 모드: Map 블록을 Selector 부터 아래로 끌면 EditFootBar 로 가는 것 (Stomp 칸 모양 그림, 떼도 블록은 지우지 않는다)
        map.stompDrag.markAt = [this, &m] (juce::Point<int> screen) -> std::optional<style::tile::DragMark>
        {
            if (! m.isStompMode() || screen.y < selector.getScreenY())
                return std::nullopt;

            return footBar.mapDropMark (screen);
        };
        map.stompDrag.image = [this] (juce::uint64 slotId, style::tile::DragMark mark) { return footBar.stompDragImage (slotId, mark); };

        addAndMakeVisible (map);
        addAndMakeVisible (paramBar);
        addAndMakeVisible (selector);
        addAndMakeVisible (footBar);
    }

    void EditView::resized()
    {
        auto area = getLocalBounds();

        // Map : ParamBar : Selector : EditFootBar = 3 : 1 : 3 : 1
        const int unit = area.getHeight() / 8;
        map.setBounds (area.removeFromTop (unit * 3));
        paramBar.setBounds (area.removeFromTop (unit));
        footBar.setBounds (area.removeFromBottom (unit));
        selector.setBounds (area);
    }

    juce::var EditView::getViewState() const
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty ("map", map.getViewState());
        obj->setProperty ("selector", selector.getViewState());
        return juce::var (obj.release());
    }

    void EditView::setViewState (const juce::var& state)
    {
        map.setViewState (state.getProperty ("map", {}));
        selector.setViewState (state.getProperty ("selector", {}));
    }

    void EditView::dragOperationStarted (const juce::DragAndDropTarget::SourceDetails& details)
    {
        footBar.dragStarted (details.description);
    }

    void EditView::dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&)
    {
        footBar.dragEnded();
    }

    // 자식에게는 visibilityChanged 가 오지 않으므로 (setVisible 은 EditView 에 불린다) 여기서 넘겨준다.
    // ParamBar, EditFootBar 는 갱신이 가벼워 그대로 둔다
    void EditView::visibilityChanged()
    {
        const bool hidden = ! isVisible();
        map.setUpdatesPaused (hidden);
        selector.setUpdatesPaused (hidden);
    }
}
