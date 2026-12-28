#pragma once
#include <atomic>
// Test-only cue from the input driver. Frontend and renderer can run on
// different threads. Never credit the shared intro camera or a respawn.
namespace NexoCameraQA {
inline std::atomic<unsigned> panning{0};
}
