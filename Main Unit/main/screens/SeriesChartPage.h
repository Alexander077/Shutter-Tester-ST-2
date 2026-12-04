#pragma once

#include "lib/MeasuredResult.h"
#include "screensCommon.h"

#define SERIES_CHART_TITLE_FONT u8g2_font_6x10_tf
#define SERIES_CHART_LABEL_FONT u8g2_font_5x7_tf

// Draws text at the cursor position (x, y) with a black plaque behind the actual glyph box.
// The plaque is computed from the text bounding box, so it works with both the classic font
// (y is the top of the glyphs) and u8g2 fonts (y is the baseline).
void drawTextWithPlaque(const char *text, int16_t x, int16_t y)
{
  Rect textBox = getStringRect(text, 0, 0);

  display->fillRect(x + textBox.x - 1, y + textBox.y - 1, textBox.width + 2, textBox.height + 2, BLACK);
  display->setCursor(x, y);
  display->print(text);
}

// Draws one chart page: compact trend chart on top and the exact value of
// every run below it (two columns of five runs: 1-5 left, 6-10 right), so a
// series of up to MEASUREMENT_SERIES_MAX_SIZE (10) runs fits on one page.
void drawSeriesChartPage(const MeasurementSeries &series, uint8_t fieldIndex)
{
  const SeriesFieldDescriptor &desc = seriesFieldDescriptors[fieldIndex];

  display->setFont(SERIES_CHART_TITLE_FONT);
  drawStringHCentered(desc.chartTitle, 15);

  display->setFont(SERIES_CHART_LABEL_FONT);

  double values[MEASUREMENT_SERIES_MAX_SIZE];
  uint8_t validIndexes[MEASUREMENT_SERIES_MAX_SIZE];
  uint8_t validCount = 0;

  for (uint8_t i = 0; i < series.storedCount; i++)
  {
    double rawValue = getSeriesFieldValue(series.results[i], (SeriesField)fieldIndex);

    if (!isSeriesFieldValueValid(rawValue))
    {
      continue;
    }

    values[validCount] = rawValue;
    validIndexes[validCount] = i;
    validCount++;
  }

  const int16_t chartX0 = 5;
  const int16_t chartX1 = 154;
  const int16_t chartY0 = 20;
  const int16_t chartY1 = 61;

  if (validCount == 0)
  {
    display->setFont(SERIES_CHART_TITLE_FONT);
    drawStringHCentered("No valid data", 55);
    display->setFont(u8g2_font_6x13_tf);
    return;
  }

  double vmin = values[0];
  double vmax = values[0];

  for (uint8_t k = 1; k < validCount; k++)
  {
    if (values[k] < vmin)
    {
      vmin = values[k];
    }

    if (values[k] > vmax)
    {
      vmax = values[k];
    }
  }

  if (vmax - vmin < 1e-9)
  {
    double pad = fabs(vmax) * 0.25;

    if (pad < 1e-9)
    {
      pad = 1.0;
    }

    vmin -= pad;
    vmax += pad;
  }
  else
  {
    double pad = (vmax - vmin) * 0.1;
    vmin -= pad;
    vmax += pad;
  }

  // first/last data points (and their ticks) are inset 5 px from the chart edges
  const int16_t pointAreaX0 = chartX0 + 5;
  const int16_t pointAreaX1 = chartX1 - 5;

  // horizontal gridlines
  const uint8_t gridLineCount = 4;

  for (uint8_t g = 0; g < gridLineCount; g++)
  {
    double fraction = (double)g / (double)(gridLineCount - 1);
    int16_t gridY = chartY0 + (int16_t)((chartY1 - chartY0) * fraction);

    display->drawLine(chartX0, gridY, chartX1, gridY, SERIES_GRID_LINE_COLOR);
  }

  // axes
  display->drawLine(chartX0, chartY0, chartX0, chartY1, SERIES_AXIS_COLOR);
  display->drawLine(chartX0, chartY1, chartX1, chartY1, SERIES_AXIS_COLOR);

  // x axis ticks and measurement number labels
  uint8_t totalMeasurements = series.storedCount > 0 ? series.storedCount : 1;

  for (uint8_t i = 0; i < totalMeasurements; i++)
  {
    double fraction = totalMeasurements == 1 ? 0.5 : (double)i / (double)(totalMeasurements - 1);
    int16_t tickX = pointAreaX0 + (int16_t)((pointAreaX1 - pointAreaX0) * fraction);

    display->drawLine(tickX, chartY1, tickX, chartY1 + 3, SERIES_AXIS_COLOR);

    char numberLabel[4];
    snprintf(numberLabel, sizeof(numberLabel), "%u", (unsigned)(i + 1));
    Rect numberRect = getStringRect(numberLabel, 0, 0);

    // place the label right below the tick (numberRect.y is negative for u8g2 fonts)
    display->setCursor(tickX - numberRect.width / 2, chartY1 + 4 - numberRect.y);
    display->print(numberLabel);
  }

  // data points
  int16_t pointX[MEASUREMENT_SERIES_MAX_SIZE];
  int16_t pointY[MEASUREMENT_SERIES_MAX_SIZE];

  for (uint8_t k = 0; k < validCount; k++)
  {
    // position the point by its measurement number, even if it is the only valid one
    double xFraction = totalMeasurements == 1 ? 0.5 : (double)validIndexes[k] / (double)(totalMeasurements - 1);
    pointX[k] = pointAreaX0 + (int16_t)((pointAreaX1 - pointAreaX0) * xFraction);

    double yFraction = (values[k] - vmin) / (vmax - vmin);
    pointY[k] = chartY1 - (int16_t)((chartY1 - chartY0) * yFraction);
  }

  // polyline between adjacent (by measurement number) valid points
  for (uint8_t k = 0; k + 1 < validCount; k++)
  {
    if (validIndexes[k + 1] != validIndexes[k] + 1)
    {
      continue;
    }

    display->drawLine(pointX[k], pointY[k], pointX[k + 1], pointY[k + 1], GREEN);
  }

  for (uint8_t k = 0; k < validCount; k++)
  {
    display->fillCircle(pointX[k], pointY[k], 2, GREEN);
  }

  // find min and max points to label them
  uint8_t minPointIndex = 0;
  uint8_t maxPointIndex = 0;

  for (uint8_t k = 1; k < validCount; k++)
  {
    if (values[k] < values[minPointIndex])
    {
      minPointIndex = k;
    }

    if (values[k] > values[maxPointIndex])
    {
      maxPointIndex = k;
    }
  }

  // Draws one value label above or below its point, flipping the side when
  // the plaque would leave the chart area or run into the run-number labels.
  auto drawPointLabel = [&](uint8_t k, bool drawAbove)
  {
    if (drawAbove && pointY[k] - 10 < chartY0)
    {
      drawAbove = false;
    }

    if (!drawAbove && pointY[k] + 9 > 63)
    {
      drawAbove = true;
    }

    int16_t labelY = drawAbove ? pointY[k] - 4 : pointY[k] + 10;

    char label[14];
    formatSeriesFieldValue((SeriesField)fieldIndex, values[k], label, sizeof(label));
    Rect labelRect = getStringRect(label, 0, 0);

    int16_t labelX = pointX[k] - labelRect.width / 2;

    if (labelX < 1)
    {
      labelX = 1;
    }

    if (labelX + labelRect.width > display->width() - 1)
    {
      labelX = display->width() - 1 - labelRect.width;
    }

    drawTextWithPlaque(label, labelX, labelY);
  };

  // label all points for small series, otherwise only min and max
  bool labelAllPoints = validCount <= 5;

  if (labelAllPoints)
  {
    for (uint8_t k = 0; k < validCount; k++)
    {
      drawPointLabel(k, k % 2 == 0);
    }
  }
  else
  {
    // keep the min label below and the max label above; force these sides
    // when the points are close horizontally so the plaques do not overlap
    drawPointLabel(minPointIndex, false);

    if (maxPointIndex != minPointIndex)
    {
      drawPointLabel(maxPointIndex, true);
    }
  }

  // exact value of every run: two columns of five runs each (1-5, 6-10)
  display->drawFastVLine(80, 74, 42, SERIES_GRID_LINE_COLOR);

  for (uint8_t slot = 0; slot < MEASUREMENT_SERIES_MAX_SIZE / 2; slot++)
  {
    for (uint8_t column = 0; column < 2; column++)
    {
      uint8_t runIndex = column * (MEASUREMENT_SERIES_MAX_SIZE / 2) + slot;

      if (runIndex >= series.storedCount)
      {
        continue;
      }

      int16_t cellX = column == 0 ? 8 : 84;
      int16_t cellY = 81 + slot * 8;

      double value = getSeriesFieldValue(series.results[runIndex], (SeriesField)fieldIndex);

      char cellBuf[20];

      if (!isSeriesFieldValueValid(value))
      {
        snprintf(cellBuf, sizeof(cellBuf), "%u -", (unsigned)(runIndex + 1));
      }
      else
      {
        char valueBuf[14];
        formatSeriesFieldValue((SeriesField)fieldIndex, value, valueBuf, sizeof(valueBuf));
        snprintf(cellBuf, sizeof(cellBuf), "%u %s", (unsigned)(runIndex + 1), valueBuf);
      }

      display->setCursor(cellX, cellY);
      display->print(cellBuf);
    }
  }

  display->setFont(u8g2_font_6x13_tf);
}
