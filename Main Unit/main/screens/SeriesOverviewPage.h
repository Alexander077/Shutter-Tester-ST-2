#pragma once

#include <math.h>
#include "lib/MeasuredResult.h"
#include "screensCommon.h"

// Statistics over the per-run average sensor time, matching the PC app
// (computeRunConsistency): sample standard deviation, spread in EV, and the
// deviation from the reference (nominal) shutter time.
struct SeriesRunStats
{
  uint8_t validRuns;
  double meanMs;
  bool hasSpread;
  double cvEv;
  double cvPercent;
  double spreadEv;
  bool hasReference;
  double devEv;
};

double seriesRunAverageMs(const MeasuredResult &res)
{
  if (res.sensor0Time > 0 && res.sensor1Time > 0)
  {
    return (res.sensor0Time + res.sensor1Time) / 2.0;
  }

  if (res.sensor0Time > 0)
  {
    return res.sensor0Time;
  }

  if (res.sensor1Time > 0)
  {
    return res.sensor1Time;
  }

  return 0;
}

void computeSeriesRunStats(const MeasurementSeries &series, SeriesRunStats &stats)
{
  stats = {};

  double averages[MEASUREMENT_SERIES_MAX_SIZE];

  for (uint8_t i = 0; i < series.storedCount && i < MEASUREMENT_SERIES_MAX_SIZE; i++)
  {
    double runAverage = seriesRunAverageMs(series.results[i]);

    if (isSeriesFieldValueValid(runAverage))
    {
      averages[stats.validRuns++] = runAverage;
    }
  }

  if (stats.validRuns == 0)
  {
    return;
  }

  double sum = 0;
  double minValue = averages[0];
  double maxValue = averages[0];

  for (uint8_t i = 0; i < stats.validRuns; i++)
  {
    sum += averages[i];

    if (averages[i] < minValue)
    {
      minValue = averages[i];
    }

    if (averages[i] > maxValue)
    {
      maxValue = averages[i];
    }
  }

  stats.meanMs = sum / stats.validRuns;

  if (series.referenceTimeMs > 0 && isfinite(series.referenceTimeMs))
  {
    stats.hasReference = true;
    stats.devEv = log2(stats.meanMs / series.referenceTimeMs);
  }

  if (stats.validRuns < 2)
  {
    return;
  }

  stats.hasSpread = true;
  stats.spreadEv = log2(maxValue / minValue);

  // CV in percent: sample SD / mean; CV in EV: sample SD of log2(run/mean).
  double squared = 0;
  double evDiffs[MEASUREMENT_SERIES_MAX_SIZE];
  double evSum = 0;

  for (uint8_t i = 0; i < stats.validRuns; i++)
  {
    double diff = averages[i] - stats.meanMs;
    squared += diff * diff;
    evDiffs[i] = log2(averages[i] / stats.meanMs);
    evSum += evDiffs[i];
  }

  stats.cvPercent = sqrt(squared / (stats.validRuns - 1)) / stats.meanMs * 100.0;

  double evMean = evSum / stats.validRuns;
  double evSquared = 0;

  for (uint8_t i = 0; i < stats.validRuns; i++)
  {
    double diff = evDiffs[i] - evMean;
    evSquared += diff * diff;
  }

  stats.cvEv = sqrt(evSquared / (stats.validRuns - 1));
}

// Labels a nominal shutter time the way cameras mark it: "1/125" for speeds
// 1/3 s and faster, "0.6s" below that; "--" when no reference is set.
void formatReferenceSpeedLabel(double referenceTimeMs, char *buf, size_t bufSize)
{
  if (referenceTimeMs <= 0 || !isfinite(referenceTimeMs))
  {
    snprintf(buf, bufSize, "--");
    return;
  }

  double speed = 1000.0 / referenceTimeMs;

  if (speed >= 3.0)
  {
    snprintf(buf, bufSize, "1/%d", (int)(speed + 0.5));
  }
  else
  {
    snprintf(buf, bufSize, "%.1fs", referenceTimeMs / 1000.0);
  }
}

// Page 0 of the series report: reference, average exposure and run consistency.
void drawSeriesOverviewPage(const MeasurementSeries &series)
{
  drawStringHCentered("Series summary", 15);

  SeriesRunStats stats;
  computeSeriesRunStats(series, stats);

  display->setFont(); // small font for the value lines

  if (stats.validRuns == 0)
  {
    display->setFont(u8g2_font_6x13_tf);
    drawStringHCentered("No data", 55);
    return;
  }

  char buf[32];
  char valueBuf[12];
  int16_t rowY = 24;
  const int16_t rowStep = 10;
  const int16_t x = 2;

  formatReferenceSpeedLabel(series.referenceTimeMs, valueBuf, sizeof(valueBuf));
  snprintf(buf, sizeof(buf), "Ref: %s", valueBuf);
  display->setCursor(x, rowY);
  display->print(buf);
  rowY += rowStep;

  formatPreciseTimeValue(stats.meanMs, valueBuf, sizeof(valueBuf));
  snprintf(buf, sizeof(buf), "Avg time: %s ms", valueBuf);
  display->setCursor(x, rowY);
  display->print(buf);
  rowY += rowStep;

  formatSpeedFractionLabel(1000.0 / stats.meanMs, valueBuf, sizeof(valueBuf));
  snprintf(buf, sizeof(buf), "Avg spd: %s", valueBuf);
  display->setCursor(x, rowY);
  display->print(buf);
  rowY += rowStep;

  if (stats.hasReference)
  {
    snprintf(buf, sizeof(buf), "Dev EV: %+.2f", stats.devEv);
    display->setCursor(x, rowY);
    display->print(buf);
    rowY += rowStep;
  }

  if (stats.hasSpread)
  {
    snprintf(buf, sizeof(buf), "CV EV: %.3f", stats.cvEv);
    display->setCursor(x, rowY);
    display->print(buf);
    rowY += rowStep;

    snprintf(buf, sizeof(buf), "CV: %.2f%%", stats.cvPercent);
    display->setCursor(x, rowY);
    display->print(buf);
    rowY += rowStep;

    snprintf(buf, sizeof(buf), "Spread: %.3f EV", stats.spreadEv);
    display->setCursor(x, rowY);
    display->print(buf);
    rowY += rowStep;
  }
  else
  {
    display->setCursor(x, rowY);
    display->print("CV EV: n/a");
    rowY += rowStep;

    display->setCursor(x, rowY);
    display->print("CV: n/a");
    rowY += rowStep;

    display->setCursor(x, rowY);
    display->print("Spread: n/a");
    rowY += rowStep;
  }

  snprintf(buf, sizeof(buf), "Runs: %u/%u", (unsigned)series.storedCount, (unsigned)series.totalCount);
  display->setCursor(x, rowY);
  display->print(buf);

  display->setFont(u8g2_font_6x13_tf);
}
