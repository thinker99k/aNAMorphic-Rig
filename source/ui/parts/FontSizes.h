#pragma once

namespace ar::style
{
    // 프로그램의 모든 글자 크기 (JUCE 글꼴 높이, px). 자리에 맞춰 줄이거나 높이로 계산하지 않는다 (CLAUDE.md 6절).
    // 크기를 정하는 조건은 나중에 따로 정한다. 지금 값은 2026-12-12 화면 그대로

    // 버튼·콤보박스 (AppLookAndFeel)
    constexpr float buttonTextSize      = 16.0f;   // TextButton, FootBar 버튼 (Tuner, Scene / Stomp, Live)
    constexpr float comboBoxTextSize    = 16.0f;   // 콤보박스 글자 (설정창, Save 모달)
    constexpr float popupMenuTextSize   = 17.0f;   // 콤보박스를 열었을 때 목록
    constexpr float windowTitleSize     = 16.9f;   // 창·모달 제목 표시줄 (제목 표시줄 높이 26 x 0.65)

    // 경고창·알림창
    constexpr float alertTitleSize      = 18.0f;   // 굵게
    constexpr float alertMessageSize    = 16.0f;
    constexpr float alertOtherSize      = 14.0f;
    constexpr float noticeListSize      = 14.0f;   // 알림창의 목록 (가져오기 실패 이름)

    // EditTopBar / LiveTopBar 프리셋 이름 (굵게)
    constexpr float editPresetTitleSize = 16.0f;
    constexpr float livePresetTitleSize = 40.0f;

    // Map
    constexpr float tileHeaderSize      = 14.0f;   // Tile 머리띠 (종류·중요 값, 굵게)
    constexpr float tileBodySize        = 12.0f;   // Tile 본문 (파일명, IN / OUT 채널)
    constexpr float mapMessageSize      = 15.0f;   // 왼쪽 위 오류·경고 문구

    // ParamBar
    constexpr float paramKnobTextSize   = 13.0f;   // 노브 이름 (굵게) / 값 팝업
    constexpr float mergeLevelTextSize  = 14.0f;   // 합류 갈래 이름 (굵게) / 레벨 dB

    // 표 (Selector, Preset Browser)
    constexpr float tableRowSize        = 14.0f;   // 행 (쓰이는 행은 굵게), Selector 검색칸
    constexpr float tableHeaderSize     = 14.0f;   // 머리줄 (굵게)

    // EditFootBar 칸
    constexpr float sceneCellNumberSize = 14.0f;   // 씬 번호 (굵게)
    constexpr float sceneCellNameSize   = 12.0f;   // 씬 이름, 이름 입력칸
    constexpr float stompCellNameSize   = 12.0f;   // Stomp 칸 파일명 (머리띠는 tileHeaderSize)

    // BottomBar
    constexpr float meterCaptionSize    = 13.0f;   // Meter 이름 (굵게) / 값, IN / OUT dB 값 칸
    constexpr float volumeKnobNameSize  = 12.0f;   // 굵게

    // 값 칸 (ValueField) 기본
    constexpr float valueFieldSize      = 13.0f;

    // 모달
    constexpr float modalLabelSize      = 15.0f;   // 설정창·Save 모달의 항목 이름
    constexpr float saveNameErrorSize   = 13.0f;   // Save 모달 이름 경고
    constexpr float licenseTextSize     = 13.0f;   // Open Source 원문

    // 튜너 모달 (게이지)
    constexpr float tunerNoteSize       = 40.0f;   // 음 이름 (굵게)
    constexpr float tunerValueSize      = 15.0f;   // 기준음 Hz, 오차 cents
    constexpr float tunerSmallSize      = 14.0f;   // 신호 없음 등
    constexpr float tunerScaleSize      = 11.0f;   // 눈금 숫자

    // Live
    constexpr float padNumberSize       = 24.0f;   // Scene Pad 번호 (굵게)
    constexpr float padNameSize         = 32.0f;   // Pad 씬 이름·Stomp 파일명
    constexpr float padStompHeaderSize  = 24.0f;   // Stomp Pad 종류 (굵게)
    constexpr float miniTunerNoteSize   = 30.0f;   // 음 이름 (굵게)
    constexpr float miniTunerCentsSize  = 16.0f;

    // Spectrum 창 (테스트용)
    constexpr float spectrumScaleSize   = 11.0f;   // 눈금 dB / Hz 숫자
    constexpr float spectrumTitleSize   = 12.0f;   // "OUTPUT" (굵게)
    constexpr float spectrumBandSize    = 11.0f;   // EQ 대역 이름 (굵게)
    constexpr float spectrumNoteSize    = 10.0f;
}
