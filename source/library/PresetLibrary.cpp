#include "PresetLibrary.h"

#include "AppPaths.h"

namespace rig
{
    namespace
    {
        juce::String choiceOf (const juce::var& value, const juce::StringArray& choices)
        {
            return value.isString() && choices.contains (value.toString()) ? value.toString()
                                                                           : choices[choices.size() - 1];
        }
    }

    const juce::StringArray& PresetLibrary::characters()
    {
        static const juce::StringArray list { "Clean", "Drive", "Hi-Gain", "Fuzzy", "Other" };
        return list;
    }

    const juce::StringArray& PresetLibrary::instruments()
    {
        static const juce::StringArray list { "Electric Guitar", "Acoustic Guitar", "Electric Bass", "Acoustic Bass", "Other" };
        return list;
    }

    juce::String PresetLibrary::characterOf (const juce::var& json)  { return choiceOf (json.getProperty ("character", {}), characters()); }
    juce::String PresetLibrary::instrumentOf (const juce::var& json) { return choiceOf (json.getProperty ("instrument", {}), instruments()); }

    void PresetLibrary::refresh()
    {
        entries.clear();

        auto files = paths::presetDir().findChildFiles (juce::File::findFiles, false, "*.json",
                                                         juce::File::FollowSymlinks::no);
        files.sort();

        for (const auto& file : files)
        {
            const auto name = file.getFileNameWithoutExtension();

            if (name.isEmpty() || entries.contains (name))
                continue;

            auto json = juce::JSON::parse (file.loadFileAsString());

            if (json.getDynamicObject() == nullptr)
            {
                file.moveFileTo (file.getSiblingFile (file.getFileName() + ".bak"));
                continue;
            }

            entries.emplace (name, Entry { name, file, std::move (json) });
        }
    }

    const PresetLibrary::Entry* PresetLibrary::find (const juce::String& name) const
    {
        const auto it = entries.find (name);
        return it != entries.end() ? &it->second : nullptr;
    }

    std::optional<juce::String> PresetLibrary::previous (const juce::String& name) const
    {
        const auto it = entries.lower_bound (name);   // name 이상인 첫 칸
        return it != entries.begin() ? std::optional<juce::String> (std::prev (it)->first) : std::nullopt;
    }

    std::optional<juce::String> PresetLibrary::next (const juce::String& name) const
    {
        const auto it = entries.upper_bound (name);
        return it != entries.end() ? std::optional<juce::String> (it->first) : std::nullopt;
    }

    std::optional<juce::String> PresetLibrary::first() const
    {
        return ! entries.empty() ? std::optional<juce::String> (entries.begin()->first) : std::nullopt;
    }

    bool PresetLibrary::save (const juce::String& name, const juce::var& json)
    {
        // 있는 프리셋이면 그 파일에 (이름의 대소문자는 있던 그대로), 없으면 새 파일에
        const auto it = entries.find (name);
        const auto storedName = it != entries.end() ? it->second.name : name;
        const auto file = it != entries.end() ? it->second.file : paths::presetDir().getChildFile (name + ".json");

        // 소수 자릿수 0 = 필요한 만큼 (기본 15 자리면 -23.3 이 -23.300000000000001 로 써진다)
        if (! paths::writeText (file, juce::JSON::toString (json, false, 0)))
            return false;

        entries.insert_or_assign (storedName, Entry { storedName, file, json });
        return true;
    }

    bool PresetLibrary::remove (const juce::String& name)
    {
        const auto it = entries.find (name);

        if (it == entries.end())
            return true;

        if (! it->second.file.moveToTrash())
            return false;

        entries.erase (it);
        return true;
    }
}
