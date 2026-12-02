#pragma once
#include <stdint.h>

enum class ReaderStatus { Searching, Offline, ReaderFault };
enum class ScanStatus { Idle, Reading, Queued, Paired, Failed };

// Times are relative to the scan start so short scans still show two flashes.
struct StatusLed {
  ReaderStatus background = ReaderStatus::Offline;
  ScanStatus scan = ScanStatus::Idle;
  uint32_t started = 0;
  uint32_t resultAt = 0;

  void beginScan(uint32_t now) {
    started = now;
    scan = ScanStatus::Reading;
  }

  void finishScan(ScanStatus result, uint32_t now) {
    const uint32_t elapsed = now - started;
    resultAt = elapsed < 400 ? 400 : elapsed;
    scan = result;
  }

  bool level(uint32_t now) {
    if (scan != ScanStatus::Idle) {
      const uint32_t elapsed = now - started;
      if (scan == ScanStatus::Reading || elapsed < resultAt) return elapsed % 200 < 100;
      const uint32_t t = elapsed - resultAt;
      if (t < 1800) {
        switch (scan) {
          case ScanStatus::Queued: return t < 1600;
          case ScanStatus::Paired: return t < 350 || (t >= 600 && t < 950);
          case ScanStatus::Failed: {
            const uint32_t phase = t % 900;
            return phase < 600 && phase % 200 < 100;
          }
          default: break;
        }
      }
      scan = ScanStatus::Idle;
    }
    switch (background) {
      case ReaderStatus::Searching: return now % 1600 < 75;
      case ReaderStatus::Offline: return now % 1000 < 500;
      case ReaderStatus::ReaderFault: {
        const uint32_t phase = now % 1800;
        return phase < 600 && phase % 200 < 100;
      }
    }
    return false;
  }
};
