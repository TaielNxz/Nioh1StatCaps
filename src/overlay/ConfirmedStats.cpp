#include "overlay/ConfirmedStats.h"

namespace nioh::statcaps::overlay {

namespace {

constexpr int StableFrames = 10;

} // namespace

void ConfirmedStats::update(const Stats& read) noexcept {
    if (!hasValues || read == accepted) {
        accepted = read;
        hasValues = true;
        candidateFrames = 0;
        return;
    }
    candidateFrames = candidateFrames > 0 && read == candidate ? candidateFrames + 1 : 1;
    candidate = read;
    if (candidateFrames >= StableFrames) {
        accepted = read;
        candidateFrames = 0;
    }
}

void ConfirmedStats::reset() noexcept {
    hasValues = false;
    candidateFrames = 0;
}

} // namespace nioh::statcaps::overlay
