#pragma once

namespace ar::style
{
    // 프로그램의 모든 글자 크기 (JUCE 글꼴 높이, px). 자리에 맞춰 줄이거나 높이로 계산하지 않는다 (CLAUDE.md 6절).
    // 크기는 단계 상수로만 정한다 (2026-12-12 Jeff). 공통·모달은 Edit 단계를 쓴다. 굵기는 항목마다 주석에 (r = 보통, b = 굵게)

    // 단계
    constexpr float editSmall  = 14.0f;   // 작음
    constexpr float editNormal = 16.0f;   // 보통
    constexpr float editLarge  = 18.0f;   // 큼 (각종 버튼류)
    constexpr float liveSmall  = 32.0f;   // 작음
    constexpr float liveNormal = 40.0f;   // 보통
    constexpr float liveLarge  = 48.0f;   // 큼

    // 공통 (AppLookAndFeel): 모든 버튼, 콤보박스, 창·모달 제목 표시줄
    constexpr float buttonTextSize      = editLarge;    // r, 토글 켜짐 b (Tuner, Scene / Stomp, Live, MUTE 포함)
    constexpr float comboBoxTextSize    = editLarge;    // r, Save 모달 이름 칸도 같은 글꼴
    constexpr float popupMenuTextSize   = editLarge;    // r, 콤보박스를 열었을 때 목록
    constexpr float windowTitleSize     = editLarge;    // r

    // 경고창·알림창
    constexpr float alertTitleSize      = editLarge;    // b
    constexpr float alertMessageSize    = editNormal;   // r
    constexpr float noticeListSize      = editNormal;   // r, 알림창의 목록 (가져오기 실패 이름)

    // BottomBar
    constexpr float meterNameSize       = editLarge;    // b, IN / CPU / OUT
    constexpr float meterValueSize      = editLarge;    // r, CPU 수치

    // 값 칸 (ValueField) 전부: 노브 값 팝업, 합류 레벨 dB, BottomBar IN / OUT dB
    constexpr float valueFieldTextSize  = editSmall;    // r

    // EditTopBar / LiveTopBar 프리셋 이름
    constexpr float editPresetTitleSize = editLarge;    // b
    constexpr float livePresetTitleSize = liveLarge;    // b

    // Map
    constexpr float tileHeaderSize      = editNormal;   // b, Tile 머리띠 (종류·중요 값)
    constexpr float tileBodySize        = editSmall;    // r, Tile 본문 (파일명, IN / OUT 채널)
    constexpr float mapMessageSize      = editSmall;    // r, 왼쪽 위 오류·경고 문구

    // ParamBar
    constexpr float paramBarNameSize    = editNormal;   // b, 조작 이름 (노브 아래 이름, 합류 슬라이더 위 Upper / Lower)

    // 목록 (Selector, Preset Browser 공통: 리스트 원칙)
    constexpr float searchBoxTextSize   = editLarge;    // r, 검색칸
    constexpr float tableHeaderSize     = editLarge;    // b, 머리줄
    constexpr float tableRowSize        = editNormal;   // r, 행 (쓰이는 행은 b)

    // EditFootBar 칸
    constexpr float sceneCellNumberSize = editNormal;   // b, 씬 번호
    constexpr float sceneCellNameSize   = editSmall;    // r, 씬 이름, 이름 입력칸
    constexpr float stompCellHeaderSize = editNormal;   // b, Stomp 칸 종류
    constexpr float stompCellNameSize   = editSmall;    // r, Stomp 칸 파일명

    // 모달
    constexpr float modalLabelSize      = editLarge;    // r, 설정창·Save 모달의 항목 이름
    constexpr float saveNameErrorSize   = editNormal;   // r, Save 모달 이름 경고
    constexpr float licenseTextSize     = editNormal;   // r, Open Source 원문

    // 튜너 모달
    constexpr float tunerNoteSize       = liveNormal;   // b, 음 이름 (Edit 단계에 없는 40, Live 보통)
    constexpr float tunerTextSize       = editLarge;    // r, 기준음, 오차 cents, 신호 없음
    constexpr float tunerScaleSize      = editSmall;    // r, 눈금 숫자

    // Live
    constexpr float padNumberSize       = liveNormal;   // b, Scene 패드 번호
    constexpr float padNameSize         = liveSmall;    // r, 씬 이름·Stomp 파일명
    constexpr float padStompHeaderSize  = liveNormal;   // b, Stomp 패드 종류
    constexpr float miniTunerNoteSize   = liveSmall;    // b, 음 이름
    constexpr float miniTunerCentsSize  = liveSmall;    // r

    // Spectrum 창 (테스트용)
    constexpr float spectrumTextSize    = editSmall;    // 제목 "OUTPUT"·대역 이름 b, 눈금·그 밖 r
}
