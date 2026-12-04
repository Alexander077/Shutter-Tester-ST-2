#pragma once

#include "lib/MeasuredResult.h"
#include "screensCommon.h"
#include "screens/MeasuredResult.h" // shutterSpeedsThirdStops[], formatThirdStopLabel()
#include "screens/SelectItemScreen.h"
#include "lib/AlexEncoder.h"

// Asks the user for the reference (nominal) shutter speed of the upcoming
// series. The list holds the nominal 1/3-stop camera markings.
// Returns the 0-based index in shutterSpeedsThirdStops[], or -1 when
// 'Go Back' was selected (or the API took over).
int16_t drawReferenceSpeedSelectionScreen()
{
  const int16_t itemsCount = (int16_t)(sizeof(shutterSpeedsThirdStops) / sizeof(shutterSpeedsThirdStops[0]));
  static char labels[sizeof(shutterSpeedsThirdStops) / sizeof(shutterSpeedsThirdStops[0])][16];
  static const char *items[sizeof(shutterSpeedsThirdStops) / sizeof(shutterSpeedsThirdStops[0])];
  static bool labelsBuilt = false;

  if (!labelsBuilt)
  {
    for (int16_t i = 0; i < itemsCount; i++)
    {
      snprintf(labels[i], sizeof(labels[i]), "%s", formatThirdStopLabel(shutterSpeedsThirdStops[i]).c_str());
      items[i] = labels[i];
    }

    labelsBuilt = true;
  }

  return drawSelectItemScreen("Reference speed", items, itemsCount);
}
