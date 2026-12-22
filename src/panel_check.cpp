// Standalone hardware check. No session, network, BLE or payment code.
#include "panel.h"
#ifndef SMARTTHING_CROWPANEL
#error The hardware check requires a CrowPanel
#endif
using panel::Action;

void preview() {
  const std::string poem[]={"A quiet screen","holds the shape of falling rain","after the clouds pass"};
  panel::draw("Display check","","Key test","Sample / no payment",false,poem);
}

void setup() {
  Serial.begin(115200);
  if (!panel::begin()) {
    for (;;) { Serial.println("Check failed: expected 8 MB flash"); delay(2000); }
  }
  Serial.println("CROWPANEL CHECK");
  preview();
}

void loop() {
  if (!panel::healthy()) {
    Serial.println("Check failed: inspect E-Paper BUSY signal and power");
    delay(2000);
    return;
  }
  const auto action=panel::input().action;
  switch (action) {
    case Action::None: break;
    case Action::Back: Serial.println("EXIT"); preview(); break;
    case Action::Primary: Serial.println("OK"); panel::draw("OK","Press MENU, turn the wheel or press EXIT to restore the sample.","Key test","No payment"); break;
    case Action::Header: Serial.println("MENU"); panel::draw("MENU","Top up button detected.","Key test","No payment"); break;
    case Action::Previous: Serial.println("PREVIOUS"); panel::draw("Previous","Previous page detected.","Key test","No payment"); break;
    case Action::Next: Serial.println("NEXT"); panel::draw("Next","Next page detected.","Key test","No payment"); break;
    default: break;
  }
  delay(10);
}
