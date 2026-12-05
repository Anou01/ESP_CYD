#pragma once

namespace ui {
void begin();
void loop();
void refresh();           // redraw informational screens (WiFi/config changed)
void startCalibration();  // touch calibration (also run automatically on first boot)
}
