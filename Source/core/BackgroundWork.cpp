#include "BackgroundWork.h"
#include <juce_audio_processors/juce_audio_processors.h>

#if JUCE_WINDOWS
 #include <windows.h>
#elif JUCE_MAC
 #include <pthread/qos.h>
#elif JUCE_LINUX || JUCE_BSD
 #include <sys/resource.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif

namespace snag::work
{

bool insideHost()
{
    const auto w = juce::PluginHostType::getPluginLoadedAs();
    return w != juce::AudioProcessor::wrapperType_Standalone
        && w != juce::AudioProcessor::wrapperType_Undefined;
}

int limitWorkers (int wanted)
{
    wanted = juce::jmax (1, wanted);
    if (! insideHost())
        return wanted;
    const int cores = juce::jmax (1, juce::SystemStats::getNumPhysicalCpus());
    const int allowed = juce::jmax (1, juce::jmin (cores / 2, cores - 2));
    return juce::jmin (wanted, allowed);
}

void lowerThisThreadIfInsideHost()
{
    if (! insideHost())
        return;
   #if JUCE_WINDOWS
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_LOWEST);      // same as JUCE's Priority::low (the job pool)
   #elif JUCE_MAC
    pthread_set_qos_class_self_np (QOS_CLASS_UTILITY, 0);   // efficiency cores first, yields to the host
   #elif JUCE_LINUX || JUCE_BSD
    setpriority (PRIO_PROCESS, (id_t) syscall (SYS_gettid), 10);   // this thread only (Linux nice is per thread)
   #endif
}

} // namespace snag::work
