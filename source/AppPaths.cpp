#include "AppPaths.h"

namespace rig::paths
{
    juce::File root()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                       .getChildFile ("aNAMorphic-Rig");
        if (! dir.isDirectory())
            dir.createDirectory();
        return dir;
    }

    juce::File namDir()
    {
        return root().getChildFile ("nam");
    }

    juce::File irDir()
    {
        return root().getChildFile ("ir");
    }

    juce::File presetDir()
    {
        return root().getChildFile ("preset");
    }

    juce::File deviceSettingsFile()
    {
        return root().getChildFile ("audio-device.xml");
    }

    juce::File settingsFile()
    {
        return root().getChildFile ("settings.json");
    }

    bool writeText (const juce::File& file, const juce::String& text)
    {
        juce::TemporaryFile temp (file, juce::TemporaryFile::useHiddenFile);

        {
            juce::FileOutputStream out (temp.getFile());

            if (! out.openedOk())
                return false;

            // 줄바꿈은 replaceWithText 기본값과 같은 "\r\n"
            const bool written = out.writeText (text, false, false, "\r\n");
            out.flush();

            if (! written || out.getStatus().failed())
                return false;
        }

        return temp.overwriteTargetFileWithTemporary();
    }

    juce::String toRelative (const juce::File& file)
    {
        return file.getRelativePathFrom (root()).replaceCharacter ('\\', '/');
    }

    juce::File fromRelative (const juce::String& path)
    {
        return root().getChildFile (path);   // Windows 에서는 JUCE 가 '/' 를 '\\' 로 바꿔 읽는다
    }

    std::filesystem::path toStdPath (const juce::File& file)
    {
       #if JUCE_WINDOWS
        return std::filesystem::path (file.getFullPathName().toWideCharPointer());
       #else
        return std::filesystem::path (file.getFullPathName().toStdString());
       #endif
    }
}
