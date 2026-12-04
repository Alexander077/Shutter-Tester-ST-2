#pragma once

#include "lib/MeasuredResult.h"
#include "screensCommon.h"
#include "lib/Images.h"
#include "lib/AlexEncoder.h"
#include "lib/serialAPI.h"
#include <mString.h>

#define SHUTTR_SPEEDS_COUNT 16
#define SPEEDS_GRAPH_BAR_LEFT_MARGIN_PX 5
#define SPEEDS_GRAPH_BAR_WIDTH_PX 146

extern const char *CurtainMovementItemsStr[CURTAN_MOVEMENT_SELECTION_SCREEN_OPTIONS_COUNT];

const uint16_t shutterSpeeds[] = {32000, 16000, 8000, 4000, 2000, 1000, 500, 250, 125, 60, 30, 15, 8, 4, 2, 1};

// Nominal 1/3-stop shutter speeds (camera markings). Every full stop spans
// exactly three third-stops, so the ticks of bracket i are entries 3*i+1 and
// 3*i+2. The ticks must use the marked speeds, not geometric thirds: on
// brackets with rounded markings (250/200/160/125, 60/50/40/30, ...) the
// geometric points visibly drift, and from 1/4 s down the markings switch to
// decimal seconds (1/4, 1/3, 0.4, 1/2, 0.6, 0.8, 1), i.e. in speed units
// 4, 3, 2.5, 2, 1.667, 1.25, 1 - not geometric 4, 3.2, 2.5, 2, 1.6, 1.3, 1.
const double shutterSpeedsThirdStops[] =
{
    32000, 25000, 20000, 16000, 12500, 10000, 8000, 6400, 5000, 4000,
    3200, 2500, 2000, 1600, 1250, 1000, 800, 640, 500, 400,
    320, 250, 200, 160, 125, 100, 80, 60, 50, 40,
    30, 25, 20, 15, 13, 10, 8, 6, 5, 4,
    3, 2.5, 2, 1.6667, 1.25, 1,
};

// Short label of a nominal 1/3-stop speed as cameras mark it: 1/X while the
// speed is 1/3 s or faster, decimal seconds below that (0.4s, 0.6s, 0.8s).
String formatThirdStopLabel(double speed)
{
  if (speed >= 3.0)
  {
    return "1/" + String((int)(speed + 0.5));
  }

  return String(1.0 / speed, 1) + "s";
}

void drawNavBar(int16_t activePageIndex, int16_t itemsCount)
{
  if (itemsCount < 2)
  {
    return; // nothing to navigate; also avoids division by zero below
  }

  int16_t navBarWidth = 120;
  int16_t navBarY = 120;
  // int16_t navBarItemsCount = RESULT_PAGES_COUNT;
  int16_t navBarLeftMargin = (display->width() - navBarWidth) / 2;
  display->drawLine(navBarLeftMargin, navBarY, navBarLeftMargin + navBarWidth, navBarY, WHITE);

  double spacingStep = (double)navBarWidth / (double)(itemsCount - 1);

  // Dense page bars (long series reports) need a smaller active marker so it
  // does not overlap the neighbouring dots.
  int16_t activeRadius = itemsCount > 16 ? 3 : 4;

  for (int8_t i = 0; i < itemsCount; i++)
  {
    int16_t spacing = (int16_t)(i * spacingStep);
    display->fillCircle(navBarLeftMargin + spacing, navBarY, i == activePageIndex ? activeRadius : 2, i == activePageIndex ? RGB565(0, 102, 153) : WHITE);
  }
}

void renderMeasuredResult(MeasuredResult &res)
{
  int16_t startEncoderVal = AlexEncoder::counter;
  int8_t prevPageIndex = -1;
  display->fillScreen(BLACK);

  while (true)
  {
    if (isApiRequestReceived)
      return;

    int16_t resultPageIndex = AlexEncoder::counter - startEncoderVal;

    if (resultPageIndex > RESULT_PAGES_COUNT - 1)
    {
      startEncoderVal = AlexEncoder::counter - (RESULT_PAGES_COUNT - 1);
      resultPageIndex = RESULT_PAGES_COUNT - 1;
    }

    if (resultPageIndex < 0)
    {
      resultPageIndex = 0;
      startEncoderVal = AlexEncoder::counter;
    }

// displayManager.drawMeasuredScreen(resultPageIndex, res);
#pragma region // display interaction
    // int8_t resultPageIndex = getInputParamsArrayInt(1);
    bool isReadingsValid = res.sensor0Time != MEASUREMENTS_IS_INVALID_VAL;

    if (!isReadingsValid)
    {
      int16_t yMargin = 25;
      int16_t step = 12;
      drawStringHCentered("Measurement result", yMargin);
      yMargin += step;
      drawStringHCentered("is invalid", yMargin);
      yMargin += step + 8;

      drawStringHCentered("Please check if shutter", yMargin);
      yMargin += step;
      drawStringHCentered("movement settings was", yMargin);
      yMargin += step;
      drawStringHCentered("set correctly", yMargin);
    }
    else
    {
      // result by sensor, shutter speed
      if (resultPageIndex >= 0 && resultPageIndex <= 1 && prevPageIndex != resultPageIndex)
      {
        display->fillScreen(BLACK);

        // double sensorTime = getInputParamsArrayFloat(2);
        double sensorTime = resultPageIndex == 0 ? res.sensor0Time : res.sensor1Time;

        drawStringHCentered("Sensor " + String(resultPageIndex + 1) + " summary", 15);

        if (sensorTime > 0) // if any data taken
        {
          display->setCursor(5, 35);

          if (sensorTime < 1.0) // less than a millisecond
          {
            display->printf("Time: %.3f ms", sensorTime);
          }
          else if (sensorTime > 1000.0) // More than a second
          {
            display->printf("Time: %.2f s", sensorTime / 1000.0);
          }
          else // between 1ms and 1s
          {
            display->printf("Time: %.2f ms", sensorTime);
          }

          if (sensorTime <= 1000.0) // show speed and graph for sensor time only under 1 second
          {
            display->setCursor(5, 50);
            double shutterSpeed = 1000.0 / sensorTime;
            String speedLabel = "Speed: ";
            String speedLabelValue = "1/" + String(shutterSpeed, 2) + " s";
            display->print(speedLabel + speedLabelValue);

            // Speeds faster than 1/32000 have no bracket on the graph.
            if (shutterSpeed <= shutterSpeeds[0])
            {
              uint16_t speedA;
              uint16_t speedB;
              uint8_t bracketIndex = 0;

              if (shutterSpeed >= shutterSpeeds[0])
              {
                // Exactly 1/32000: show the point at the left end of the graph.
                speedA = shutterSpeeds[0];
                speedB = shutterSpeeds[1];
              }
              else
              {
                speedA = shutterSpeeds[1];
                speedB = shutterSpeeds[0];

                for (size_t i = 1; i < SHUTTR_SPEEDS_COUNT; i++)
                {
                  if (shutterSpeeds[i] <= shutterSpeed)
                  {
                    speedA = shutterSpeeds[i - 1];
                    speedB = shutterSpeeds[i];
                    bracketIndex = i - 1;
                    break;
                  }
                }
              }

              display->drawXBitmap(SPEEDS_GRAPH_BAR_LEFT_MARGIN_PX, 80, SensorResultGraphImagBits, SENSOR_RESULT_GRAPH_IMAGE_WIDTH, SENSOR_RESULT_GRAPH_IMAGE_HEIGHT, WHITE);

              // 1/3-stop ticks on the nominal speeds of the current bracket,
              // placed with the same logarithmic scale as the measurement point.
              display->setFont(u8g2_font_5x7_tf);

              for (uint8_t t = 1; t <= 2; t++)
              {
                double tickSpeed = shutterSpeedsThirdStops[bracketIndex * 3 + t];
                double tickPercents = 1.0 - log2(tickSpeed / (double)speedB) / log2((double)speedA / (double)speedB);
                int16_t tickX = SPEEDS_GRAPH_BAR_LEFT_MARGIN_PX + 2 + (int16_t)(SPEEDS_GRAPH_BAR_WIDTH_PX * tickPercents);
                display->drawLine(tickX, 81, tickX, 85, WHITE);

                String tickLabel = formatThirdStopLabel(tickSpeed);
                Rect tickLabelRect = getStringRect(tickLabel.c_str(), 0, 0);
                display->setCursor(tickX - tickLabelRect.width / 2, 93);
                display->print(tickLabel);
              }

              display->setFont(u8g2_font_6x13_tf);

              display->setCursor(5, 105);
              display->printf("1/%d", speedA);
              String speedBstr = speedB == 1 ? String(speedB) : "1/" + String(speedB);
              Rect speedBRect = getStringRect(speedBstr.c_str(), 0, 0);
              display->setCursor(160 - speedBRect.width - 5, 105);
              display->printf(speedBstr.c_str());

              // Stops are logarithmic in time, so interpolate by log2 of the
              // speed; nominal 1/3-stop readings then land on the ticks above.
              double resultPercents = 1.0 - log2(shutterSpeed / (double)speedB) / log2((double)speedA / speedB);
              double speedPointLeftMargin = SPEEDS_GRAPH_BAR_WIDTH_PX * resultPercents;

              int16_t circleX = SPEEDS_GRAPH_BAR_LEFT_MARGIN_PX + 2 + (int16_t)speedPointLeftMargin;
              int16_t circleY = 83;
              display->fillCircle(circleX, circleY, 3, GREEN);

              Rect speedLabelRect = getStringRect(speedLabelValue.c_str(), 0, 0);
              display->drawLine(circleX, circleY, 5 + speedLabelRect.width + 40, 52, GREEN);
              display->drawLine(5 + speedLabelRect.width + 40, 52, 45, 52, GREEN);
            }
          }
        }
        else
        {
          if (sensorTime == SENSOR_LIGHT_IS_TOO_DIM)
          {
            drawStringHCentered("Light is too dim", 40);
          }

          if (sensorTime == SENSOR_LIGHT_IS_TOO_BRIGHT)
          {
            drawStringHCentered("Light is too bright", 40);
          }

          if (sensorTime == SENSOR_TIME_IS_TOO_SHORT)
          {
            drawStringHCentered("Sensor time is too short", 40);
          }
        }

        prevPageIndex = resultPageIndex;
        drawNavBar(resultPageIndex, RESULT_PAGES_COUNT);
      }

      // 1-st and 2-nd curtain speeds and timings
      if (resultPageIndex == 2 && prevPageIndex != resultPageIndex)
      {
        display->fillScreen(BLACK);
        uint8_t curPos = 22;

        if (res.curtain1spanAtime == BOTH_SENSORS_MEASUREMENTS_REQUIRED) // no curtain data
        {
          drawStringHCentered("No curtain data", 30);
          drawStringHCentered("Measurements from both", 55);
          drawStringHCentered("sensors are required", 70);
        }
        else if (res.curtain1spanAtime == NOT_AVAILABLE_FOR_LEAF_SHUTERS) // no curtain data
        {
          drawStringHCentered("Curtain data is not", 40);
          drawStringHCentered("available for", 55);
          drawStringHCentered("leaf shutters", 70);
        }
        else
        {
          drawStringHCentered("1st curtain", 15);
          const uint8_t lineSpacing = 11;

          display->setFont();

          display->setCursor(0, curPos);
          display->printf(" Speed b/w sen.: %1.2f m/s", res.curtain1spanAspeed);
          curPos += lineSpacing;

          display->setCursor(0, curPos);
          display->printf("  Time b/w sen.: %1.2f ms", res.curtain1spanAtime);
          curPos += lineSpacing;

          display->setCursor(0, curPos);
          display->printf(" Est. tot. time: %1.2f ms", res.curtain1TotalTime);
          curPos += lineSpacing + 15;

          display->setCursor(0, curPos);
          display->setFont(u8g2_font_6x13_tf);

          drawStringHCentered("2nd curtain", curPos);

          curPos += 5;

          display->setFont();

          display->setCursor(0, curPos);
          display->printf(" Speed b/w sen.: %1.2f m/s", res.curtain2spanAspeed);
          curPos += lineSpacing;

          display->setCursor(0, curPos);
          display->printf("  Time b/w sen.: %1.2f ms", res.curtain2spanAtime);
          curPos += lineSpacing;

          display->setCursor(0, curPos);
          display->printf(" Est. tot. time: %1.2f ms", res.curtain2TotalTime);
          curPos += lineSpacing + 5;

          display->setFont(u8g2_font_6x13_tf);
        }

        prevPageIndex = resultPageIndex;
        drawNavBar(resultPageIndex, RESULT_PAGES_COUNT);
      }

      if (resultPageIndex == 3 && prevPageIndex != resultPageIndex)
      {
        display->fillScreen(BLACK);

        mString<30> title;
        title += "Estimated slit width";

        drawStringHCentered(title, 15);
        const uint8_t lineSpacing = 11;
        uint8_t curPos = 22;

        display->setFont();
        display->setCursor(0, curPos);

        if (res.slitWidthSensor0 == BOTH_SENSORS_MEASUREMENTS_REQUIRED)
        {
          drawStringHCentered("Measurements from both", 27);
          drawStringHCentered("sensors are required", 37);
          curPos += lineSpacing * 2;
        }
        else if (res.slitWidthSensor0 == NOT_AVAILABLE_FOR_LEAF_SHUTERS)
        {
          drawStringHCentered("Not available", 27);
          drawStringHCentered("for leaf shutters", 37);
          curPos += lineSpacing * 2;
        }
        else
        {
          display->printf(" By sensor 1: %1.2f mm", res.slitWidthSensor0);
          curPos += lineSpacing;
          display->setCursor(0, curPos);
          display->printf(" By sensor 2: %1.2f mm", res.slitWidthSensor1);
          curPos += lineSpacing;
          display->setCursor(0, curPos);
          display->printf(" On average: %1.2f mm", res.slitWidthAverage);
        }

        curPos += lineSpacing + 10;

        title = "Other data";
        display->setFont(u8g2_font_6x13_tf);
        drawStringHCentered(title, curPos + 5);
        display->setFont();

        curPos += lineSpacing + 3;
        display->setCursor(0, curPos);
        display->printf(" Used sensor.: %s", SensorTypeStr[(uint8_t)res.usedSensorType]);

        curPos += lineSpacing;
        display->setCursor(0, curPos);
        display->printf(" Sel.curt.mov.: %s", CurtainMovementItemsStr[(int8_t)res.selectedCurtainMovement]);

        display->setFont(u8g2_font_6x13_tf);

        prevPageIndex = resultPageIndex;
        drawNavBar(resultPageIndex, RESULT_PAGES_COUNT);
      }
    }
#pragma endregion // end of display interaction

    if (button.isClicked())
    {
      return;
    }

    vTaskDelay(1 / portTICK_PERIOD_MS);
  }
}