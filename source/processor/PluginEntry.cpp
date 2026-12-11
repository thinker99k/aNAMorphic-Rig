#include "Processor.h"

// 플러그인 포맷 래퍼(AU 등)가 프로세서를 만들 때 부르는 진입점. Standalone 은 Main.cpp 가 Processor 를 직접 만든다
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ar::Processor (ar::Host::plugin);
}
