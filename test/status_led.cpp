#include <cassert>
#include <initializer_list>
#include "../src/status_led.h"

int main() {
  StatusLed led;
  assert(led.level(499) && !led.level(500));
  led.background = ReaderStatus::Searching;
  assert(led.level(0) && !led.level(75) && led.level(1600));

  // A fast response still leaves two visible scan flashes, even across rollover.
  const uint32_t start = UINT32_MAX - 100;
  auto at = [&](uint32_t t) { return led.level(start + t); };
  led.beginScan(start);
  led.finishScan(ScanStatus::Queued, start + 35);
  assert(at(0) && !at(100) && at(200) && !at(300));
  assert(at(400) && at(1999) && !at(2000));
  at(2200);
  assert(led.scan == ScanStatus::Idle);

  led.beginScan(100);
  assert(led.level(2500) && !led.level(2600));
  led.finishScan(ScanStatus::Failed, 2700);
  for (uint32_t group : {0u, 900u}) {
    for (uint32_t pulse : {0u, 200u, 400u}) {
      assert(led.level(2700 + group + pulse));
      assert(!led.level(2800 + group + pulse));
    }
    assert(!led.level(3300 + group));
  }
  led.beginScan(5000);
  led.finishScan(ScanStatus::Paired, 5200);
  assert(led.level(5400) && !led.level(5750) && led.level(6000) && !led.level(6350));
  led.background = ReaderStatus::ReaderFault;
  assert(led.level(7200) && !led.level(7300) && led.level(7400));
  assert(!led.level(7800) && led.level(9000));
}
