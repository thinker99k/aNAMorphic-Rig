#pragma once

#include <juce_graphics/juce_graphics.h>

namespace ar::style
{
    // 프로그램의 모든 색. 쓰임새 이름으로 (값이 같아도 쓰임새가 다르면 이름을 따로, 공용 "강조색" 같은 이름은 두지 않는다. CLAUDE.md 6절)
    // JUCE LookAndFeel 의 테마 색(findColour)은 여기 없다

    // 흐리게 하는 값 (2026-12-13 Jeff, 다른 값을 따로 두지 않는다):
    //  투명도로 흐릴 때는 늘 dimAlpha. 색으로 흐릴 때는 상태 세 단계 (CLAUDE.md 6절):
    //   켜짐 = 그대로 / 꺼짐 = 다시 켤 수 있음 (채도만 조금 남김, 어둡게 하지 않음) / 비활성 = 지금 쓸 수 없음 (채도 0 + disabledDarken).
    //  비활성은 반투명 대신 색으로 (원래 색이 비치고 바탕에 따라 달라 보여서). 바탕·테두리·글자·아이콘·눈금 모두,
    //  켜짐 표시(주황·굵게)는 감춘다 (상태는 그대로, 다시 활성이면 돌아온다)
    constexpr float dimAlpha = 0.5f;
    constexpr float offSaturation = 0.25f;
    constexpr float disabledDarken = 0.1f;

    inline juce::Colour offColour (juce::Colour c)      { return c.withSaturation (offSaturation); }
    inline juce::Colour disabledColour (juce::Colour c) { return c.withSaturation (0.0f).darker (disabledDarken); }
    inline juce::Colour enabledOr (bool enabled, juce::Colour c) { return enabled ? c : disabledColour (c); }

    // LiveTopBar / LiveFootBar
    inline const juce::Colour liveBarFill            { 0xff323c44 };
    inline const juce::Colour liveBarBorder          { 0xff4c5860 };

    // 칸 모양 버튼 (Live ◀ ▶, 꺼진 Tuner 버튼). 갈 곳이 없는 ◀ ▶ = 비활성 색 (Style.h disabledColour)
    inline const juce::Colour buttonBoxFill          { 0xff2a343b };
    inline const juce::Colour buttonBoxBorder        { 0xff8a949b };
    inline const juce::Colour stepArrow              { 0xfff2f4f5 };

    // 표시 칸 (프리셋 이름, MiniTuner)
    inline const juce::Colour displayBoxFill         { 0xff1c2328 };
    inline const juce::Colour displayBoxBorder       { 0xff4c5860 };
    inline const juce::Colour presetTitleText        { 0xfff2f4f5 };

    // Live 버튼 (LiveFootBar, 켜짐)
    inline const juce::Colour liveButtonOn           { 0xff35c435 };
    inline const juce::Colour liveButtonOnFill       { 0xff1c3b22 };

    // Tuner 버튼 (FootBar)
    inline const juce::Colour tunerButtonOn          { 0xffffa500 };
    inline const juce::Colour tunerButtonOnFill      { 0xff3b2c12 };
    inline const juce::Colour tunerButtonOffText     { 0xffaeb7bd };

    // Scene / Stomp 스위치 (FootBar)
    inline const juce::Colour sceneModeOn            { 0xffd9534f };
    inline const juce::Colour sceneModeOnFill        { 0xff3b1c1c };
    inline const juce::Colour stompModeOn            { 0xff4a90d9 };
    inline const juce::Colour stompModeOnFill        { 0xff1c2a3b };
    inline const juce::Colour modeSwitchOffText      = juce::Colour (0xffaeb7bd).withAlpha (dimAlpha);   // 지금 모드가 아닌 쪽 글자

    // MUTE (BottomBar, 켜짐)
    inline const juce::Colour muteOn                 { 0xffffa500 };
    inline const juce::Colour muteOnFill             { 0xff3b2c12 };

    // 튜너 뮤트 (튜너 모달 M, LiveFootBar Tuner Mute, 켜짐). MUTE 와 같은 모양
    inline const juce::Colour tunerMuteOn            { 0xffffa500 };
    inline const juce::Colour tunerMuteOnFill        { 0xff3b2c12 };

    // ParamBar 묶음 구분선 | (drawCellSeparator)
    inline const juce::Colour paramBarSeparator     { 0xff4c5860 };

    // Map: Stomp 에 묶인 블록 테두리 (Edit Stomp 모드)
    inline const juce::Colour stompBoundBorder       { 0xff4a90d9 };

    // 튜너 상태 (튜너 모달 게이지, MiniTuner)
    inline const juce::Colour tunerNoSignal          { 0xff808080 };
    inline const juce::Colour tunerInTune            { 0xff32cd32 };
    inline const juce::Colour tunerOffPitch          { 0xffffa500 };

    // Undo / Redo 로 되돌아간 곳 강조 (drawHighlight, 투명도는 시간에 따라)
    inline const juce::Colour undoHighlight          { 0xffffff00 };

    // 위 경계선 (Selector, ParamBar)
    inline const juce::Colour selectorTopLine        { 0x66000000 };
    inline const juce::Colour paramBarTopLine        { 0x66000000 };

    // BottomBar Meter
    inline const juce::Colour meterLevel             { 0xff32cd32 };   // IN / OUT
    inline const juce::Colour meterCpu               { 0xffffa500 };
    inline const juce::Colour meterOver              { 0xffff0000 };   // 90 % 넘음
    inline const juce::Colour meterTrack             { 0x80000000 };
    inline const juce::Colour meterCaption           { 0xffd3d3d3 };

    // 노브 (KnobLookAndFeel)
    inline const juce::Colour knobBody               { 0xff2a2a2a };
    inline const juce::Colour knobTrack              = juce::Colour (0xff555555).darker (0.4f);
    inline const juce::Colour knobValue              { 0xffd9822b };
    inline const juce::Colour knobPointer            { 0xe6ffffff };

    // 전원 버튼 (블록 전원 = PowerButton, 합류 갈래 전원 = SubPowerButton)
    inline const juce::Colour powerOn                { 0xff32cd32 };
    inline const juce::Colour subPowerOn             { 0xffff0000 };
    inline const juce::Colour powerOff               { 0xff808080 };   // 비활성은 disabledColour (powerOff)
    inline const juce::Colour powerBackground        { 0xff000000 };   // 투명도는 상태에 따라

    // 귀퉁이 버튼 (CornerButton: 씬 이름 저장 체크 등)
    inline const juce::Colour cornerButtonFill       { 0x59000000 };
    inline const juce::Colour cornerButtonLine       { 0xb3808080 };
    inline const juce::Colour cornerCheckOn          { 0xff32cd32 };
    inline const juce::Colour cornerPencilOn         { 0xff808080 };
    inline const juce::Colour cornerSymbol           { 0xffffffff };   // 투명도는 상태에 따라

    // 값 칸 (ValueField)
    inline const juce::Colour valueFieldFill         { 0xff1e1e1e };
    inline const juce::Colour valueFieldBorder       { 0x99808080 };
    inline const juce::Colour valueFieldBorderHover  { 0xe6ffffff };
    inline const juce::Colour valueFieldText         { 0xffffffff };
    inline const juce::Colour valueFieldEditorClear  { 0x00000000 };

    // 창·모달
    inline const juce::Colour alertOutlineNone       { 0x00000000 };   // 경고창 테두리는 drawAlertBox 가 직접 그린다
    inline const juce::Colour windowCloseButton      { 0xff9a131d };
    inline const juce::Colour windowCloseBackground  { 0xff808080 };   // LookAndFeel 색을 못 얻을 때
    inline const juce::Colour modalFallbackBackground{ 0xff555555 };   // 부모가 없을 때 모달 바탕
    inline const juce::Colour tunerModalFallbackBackground { 0xff555555 };
    inline const juce::Colour tunerPitchText         { 0xffffffff };

    // Save 모달
    inline const juce::Colour saveNameErrorText      = juce::Colour (0xffff0000).brighter (0.2f);
    inline const juce::Colour saveNameErrorOutline   { 0xffff0000 };
    inline const juce::Colour saveNameLimitFlash     { 0xffff0000 };   // 32자 넘김 깜빡임 (밝기·투명도는 시간에 따라)

    // 표 (Selector, Preset Browser)
    inline const juce::Colour tableRowStripe         { 0x0affffff };
    inline const juce::Colour tableRowLine           { 0x40808080 };
    inline const juce::Colour tableColumnLine        { 0x40808080 };
    inline const juce::Colour tableSortArrow         { 0x99000000 };

    // 합류 레벨 페이더 (ParamBar)
    inline const juce::Colour faderGroove            { 0x8c000000 };
    inline const juce::Colour faderCap               { 0xff3c3c3c };
    inline const juce::Colour faderCapBorder         { 0xff808080 };
    inline const juce::Colour faderCapLine           { 0xffffffff };

    // Map
    inline const juce::Colour mapDropHint            { 0x1fffffff };   // 끄는 동안 놓을 수 있는 자리 전부
    inline const juce::Colour mapDropHighlight       { 0x59ffffff };   // 놓을 자리
    inline const juce::Colour mapDropHover           { 0xccffffff };   // 그중 커서 밑
    inline const juce::Colour mapLineOn              { 0xffffffff };
    inline const juce::Colour mapLineOff             = juce::Colour (0xffffffff).withAlpha (dimAlpha);   // 꺼진 선 = 켜진 선 흐리게 (점선)
    inline const juce::Colour mergeButtonSelected    { 0xffffffff };
    inline const juce::Colour mapErrorText           = juce::Colour (0xffff0000).brighter (0.2f);
    inline const juce::Colour mapWarningText         { 0xffffff00 };

    // Tile (Map 블록, IN / OUT, EditFootBar Stomp 칸, 끄는 그림)
    inline const juce::Colour tileNam                { 0xffd9822b };
    inline const juce::Colour tileIr                 { 0xff4a8a52 };   // Celestion Greenback 뒤판 같은 탁한 초록 (Stomp 파랑과 구분)
    inline const juce::Colour tileEmptyBand          { 0xff555555 };
    inline const juce::Colour tileEmptyFill          { 0xff1e1e1e };
    inline const juce::Colour tileEmptyFrame         = juce::Colour (0xff808080).darker();
    inline const juce::Colour tileEndpointBand       { 0xff8e989b };
    inline const juce::Colour tileEndpointFill       { 0xff263238 };
    inline const juce::Colour tileText               { 0xffffffff };
    inline const juce::Colour tileDimmedText         { 0xffffffff };   // 꺼진 블록 글자 (꺼짐은 어둡게 하지 않는다)
    inline const juce::Colour tileSelectedFrame      { 0x99ffffff };   // 살짝 투명 (밑의 Stomp 파랑이 비친다)
    inline const juce::Colour tileErrorSlash         { 0xffff0000 };
    inline const juce::Colour tileErrorFrame         { 0xffff0000 };
    inline const juce::Colour markRemove             { 0xffff0000 };
    inline const juce::Colour markAdd                = juce::Colour (0xff32cd32).darker (0.2f);
    inline const juce::Colour markChange             { 0xffc9a227 };   // 대체 / 스왑
    inline const juce::Colour markSymbol             { 0xffffffff };

    // EditFootBar 칸
    inline const juce::Colour footDropHint           { 0x1fffffff };
    inline const juce::Colour footDropHighlight      { 0x59ffffff };
    inline const juce::Colour footDropHover          { 0xccffffff };
    inline const juce::Colour cellDropFlash          { 0xffffa500 };   // 놓은 뒤 깜빡임 (밝기·투명도는 시간에 따라)
    inline const juce::Colour sceneCellFill          { 0xff3a4148 };
    inline const juce::Colour sceneCellCurrent       { 0xffd3d3d3 };
    inline const juce::Colour cellRenameFill         = juce::Colour (0x66000000).overlaidWith (juce::Colour (0xff1e2328));
    inline const juce::Colour cellBorder             { 0x99808080 };
    inline const juce::Colour cellBorderRenaming     { 0xff808080 };
    inline const juce::Colour sceneCellText          { 0xffffffff };
    inline const juce::Colour sceneCellTextCurrent   { 0xff000000 };
    inline const juce::Colour cellNameEditorClear    { 0x00000000 };

    // Live Pad
    inline const juce::Colour padFill                { 0xff3b454d };
    inline const juce::Colour padBorder              { 0xff4c5860 };
    inline const juce::Colour padActiveFill          { 0xffd0d0d0 };
    inline const juce::Colour padActiveBorder        { 0xfff2f4f5 };
    inline const juce::Colour padTextDark            { 0xff1c2328 };
    inline const juce::Colour padTextLight           { 0xfff2f4f5 };
    inline const juce::Colour padNam                 { 0xffd9822b };
    inline const juce::Colour padIr                  { 0xff4a8a52 };
    inline const juce::Colour padEmptyBand           { 0xff555555 };
    inline const juce::Colour padEmptyFill           { 0xff1e1e1e };
    inline const juce::Colour padEmptyFrame          = juce::Colour (0xff808080).darker();
    inline const juce::Colour padStompText           { 0xffffffff };
    inline const juce::Colour padStompTextOff        { 0xffffffff };   // 꺼짐은 어둡게 하지 않는다

    // 튜너 화면 글자·눈금
    inline const juce::Colour tunerScale             { 0xb3ffffff };
    inline const juce::Colour tunerText              { 0xffffffff };
    inline const juce::Colour miniTunerUnlit         { 0xff4c5860 };
    inline const juce::Colour miniTunerText          { 0xffffffff };

    // Spectrum 창 (테스트용)
    inline const juce::Colour spectrumBackground     { 0xff141414 };
    inline const juce::Colour spectrumGrid           = juce::Colour (0xff555555).darker (0.3f);
    inline const juce::Colour spectrumCurve          { 0xff32cd32 };
    inline const juce::Colour spectrumBand           { 0x99ffa500 };   // EQ 대역 경계선과 이름
    inline const juce::Colour spectrumScale          { 0xff808080 };
    inline const juce::Colour spectrumTitle          { 0xffd3d3d3 };
}
