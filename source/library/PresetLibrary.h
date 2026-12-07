#pragma once

#include <juce_core/juce_core.h>

#include <map>
#include <optional>

namespace rig
{
    // 프리셋 목록 (메시지 스레드 전용).
    //
    // 파일 = preset/{이름}.json. 이름이 프리셋을 가리키는 유일한 값이고 (대소문자는 구분하지 않는다) 파일명에만 있다.
    // preset/ 바로 아래만 본다 (하위 폴더 무시, 심볼릭 링크는 따라가지 않는다).
    //
    // 디스크는 refresh() (앱 시작, Preset Browser 의 Refresh) 때만 읽고 그 밖에는 메모리의 목록만 본다.
    // 목록은 이름순 (대소문자 무시, 숫자는 크기순: "Lead 2" < "Lead 10"). ◀ ▶ 와 Preset Browser 가 같은 순서를 쓴다.
    // 코드에 들어 있는 프리셋 (Default) 은 파일이 아니라 여기에 없다 (RigModel)
    class PresetLibrary final
    {
    public:
        static constexpr int maxNameLength = 32;   // 글자(코드 포인트) 수

        // 이름에 쓸 수 없는 글자 (파일명이라서)
        static constexpr const char* forbiddenNameCharacters = "/:\\*?\"<>|";

        // 파일 내용의 "character" / "instrument" 는 아래 글자 그대로. 목록에 없는 값은 마지막 칸 (Other)
        static const juce::StringArray& characters();
        static const juce::StringArray& instruments();
        static juce::String characterOf (const juce::var& json);
        static juce::String instrumentOf (const juce::var& json);

        struct Entry
        {
            juce::String name;
            juce::File file;
            juce::var json;   // 파일 내용 (RigModel 이 읽는다)
        };

        // 이름순: 대소문자 무시 자연 정렬. 같은 이름 = 대소문자만 다른 이름
        struct NameLess
        {
            bool operator() (const juce::String& a, const juce::String& b) const
            {
                const int natural = a.compareNatural (b, false);
                return natural != 0 ? natural < 0 : a.compareIgnoreCase (b) < 0;   // "a1" 과 "a01" 은 다른 이름
            }
        };

        using Map = std::map<juce::String, Entry, NameLess>;

        // preset/ 를 다시 읽는다. JSON 객체로 읽히지 않는 파일은 이름 뒤에 .bak 을 붙여 치우고 목록에서 뺀다
        void refresh();

        const Map& all() const noexcept { return entries; }
        const Entry* find (const juce::String& name) const;

        // 이름순 이웃 (끝에서 돌지 않는다). name 은 목록에 없어도 된다
        std::optional<juce::String> previous (const juce::String& name) const;
        std::optional<juce::String> next (const juce::String& name) const;
        std::optional<juce::String> first() const;

        // 그 이름의 프리셋을 쓴다 (있으면 덮어쓰고 없으면 새로 만든다). 못 쓰면 false, 아무것도 바뀌지 않는다
        bool save (const juce::String& name, const juce::var& json);

        // 파일을 휴지통으로 보내고 목록에서 뺀다. 못 보내면 false, 아무것도 바뀌지 않는다
        bool remove (const juce::String& name);

    private:
        Map entries;
    };
}
