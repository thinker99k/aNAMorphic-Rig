#include "EditView.h"

namespace rig
{
    EditView::EditView (RigModel& m, juce::AudioDeviceManager* dm, const juce::AudioProcessor& p)
        : chainView (m, dm, p),
          paramBar (m),
          blockEditor (m),
          footBar (m)
    {
        footBar.onLiveClicked = [this] { if (onLiveClicked) onLiveClicked(); };
        footBar.onTunerClicked = [this] { if (onTunerClicked) onTunerClicked(); };
        blockEditor.onRefresh = [this] { if (onRefresh) onRefresh(); };

        // Edit Stomp 모드: 패치맵 블록을 선택기부터 아래로 끌면 EditFootBar 로 가는 것 (Stomp 칸 모양 그림, 떼도 블록은 지우지 않는다)
        chainView.stompDrag.markAt = [this, &m] (juce::Point<int> screen) -> std::optional<block::DragMark>
        {
            if (! m.isStompMode() || screen.y < blockEditor.getScreenY())
                return std::nullopt;

            return footBar.mapDropMark (screen);
        };
        chainView.stompDrag.image = [this] (juce::uint64 slotId, block::DragMark mark) { return footBar.stompDragImage (slotId, mark); };

        addAndMakeVisible (chainView);
        addAndMakeVisible (paramBar);
        addAndMakeVisible (blockEditor);
        addAndMakeVisible (footBar);
    }

    void EditView::resized()
    {
        auto area = getLocalBounds();

        // 패치맵 : 파라미터 바 : 블록 선택기 : EditFootBar = 3 : 1 : 3 : 1
        const int unit = area.getHeight() / 8;
        chainView.setBounds (area.removeFromTop (unit * 3));
        paramBar.setBounds (area.removeFromTop (unit));
        footBar.setBounds (area.removeFromBottom (unit));
        blockEditor.setBounds (area);
    }

    juce::var EditView::getViewState() const
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty ("map", chainView.getViewState());
        obj->setProperty ("selector", blockEditor.getViewState());
        return juce::var (obj.release());
    }

    void EditView::setViewState (const juce::var& state)
    {
        chainView.setViewState (state.getProperty ("map", {}));
        blockEditor.setViewState (state.getProperty ("selector", {}));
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
        chainView.setUpdatesPaused (hidden);
        blockEditor.setUpdatesPaused (hidden);
    }
}
