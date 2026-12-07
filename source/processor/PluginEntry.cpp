#include "RigProcessor.h"

// 플러그인 포맷 래퍼(AUv3 등)가 프로세서를 만들 때 부르는 진입점. Standalone 은 Main.cpp 가 RigProcessor 를 직접 만든다
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new rig::RigProcessor (rig::Host::plugin);
}
