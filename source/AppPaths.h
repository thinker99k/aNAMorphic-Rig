#pragma once

#include <juce_core/juce_core.h>

#include <filesystem>

// 사용자 데이터 위치. OS에 상관없이 "문서 폴더/aNAMorphic-Rig" 아래에 둔다.
//   Linux   : /home/<user>/Documents/aNAMorphic-Rig
//   macOS   : /Users/<user>/Documents/aNAMorphic-Rig
//   Windows : C:\Users\<user>\Documents\aNAMorphic-Rig
//
//   aNAMorphic-Rig/
//   ├── settings.json        앱 전역 설정: 입력/출력 볼륨, 튜너 기준음, 마지막 프리셋 번호
//   ├── audio-device.xml     오디오 장치 설정
//   ├── nam/                 *.nam 캡처 (Selector 목록)
//   ├── ir/                  *.wav IR   (Selector 목록)
//   └── preset/              {번호}_{이름}.json 프리셋 (PresetLibrary)
//
// 처음 실행할 때 빠진 폴더/파일은 defaults::ensureAll() 이 만든다.
namespace ar::paths
{
    juce::File root();                    // ~/Documents/aNAMorphic-Rig (없으면 생성)
    juce::File namDir();                  // .../nam    (*.nam 검색 위치)
    juce::File irDir();                   // .../ir     (*.wav 검색 위치)
    juce::File presetDir();                // .../preset
    juce::File deviceSettingsFile();      // .../audio-device.xml
    juce::File settingsFile();            // .../settings.json (앱 전역 설정)

    // 텍스트 파일을 통째로 다시 쓴다 (성공 = true). 숨은 임시 파일에 다 쓴 뒤에만 교체하므로 실패해도 원본은 그대로.
    // File::replaceWithText 는 임시 파일 쓰기 실패를 보지 않고 교체해 디스크가 가득 차면 원본이 잘린다 (XmlElement::writeTo 와 같은 방식)
    bool writeText (const juce::File& file, const juce::String& text);

    // 프리셋 안의 파일 경로 = 뿌리(root) 기준 path, 구분 글자는 늘 '/' (예: "nam/pack/drive.nam").
    // 메모리 안에서는 전체 주소(juce::File)만 쓰고, 프리셋을 읽고 쓰는 경계에서만 바꾼다.
    juce::String toRelative (const juce::File& file);
    juce::File fromRelative (const juce::String& path);

    // juce::File -> std::filesystem::path. Windows에서 한글 경로가 깨지지 않도록 wide 문자열 사용.
    std::filesystem::path toStdPath (const juce::File& file);
}

namespace ar::defaults
{
    // 처음 실행(또는 파일이 지워지거나 깨진 경우)에 필요한 폴더/파일을 만든다. 앱을 시작할 때 Model 보다 먼저 부른다 (Main.cpp).
    //  - nam/, ir/, preset/ 폴더 (프리셋 파일은 만들지 않는다: 하나도 없으면 내장 프리셋 Default 로 연다)
    //  - settings.json : 없거나, 0 바이트거나, JSON 객체가 아니면 기본값(version 1, 입력/출력 0 dB, 기준음 440)으로 쓰고
    //                    (깨진 파일은 settings.json.bak 으로 먼저 복사), 빠진 키만 있으면 그 키만 채운다
    // audio-device.xml 은 장치를 연 뒤에 만들어야 하므로 DeviceBridge 에서 처리한다.
    void ensureAll();
}
