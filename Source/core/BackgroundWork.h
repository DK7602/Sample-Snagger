#pragma once

// How hard Sample Snagger's heavy background work (AI stem split, audio to MIDI) may push the computer.
//
// The standalone app has the computer to itself, so it uses every core at normal priority.
// Inside a DAW the host's audio threads come first: a busy session (dozens of tracks and plug-ins)
// needs those cores to keep playing without crackles, so the work uses at most half the physical
// cores (always leaving two free) and runs below normal priority.

namespace snag::work
{
    /** True when loaded as a plug-in in a host (not the standalone app, not the test runner). */
    bool insideHost();

    /** How many worker threads to use when `wanted` would be ideal on an idle computer. */
    int limitWorkers (int wanted);

    /** Call at the start of a worker thread: inside a host it drops the thread below normal priority. */
    void lowerThisThreadIfInsideHost();
}
