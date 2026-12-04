#pragma once

#include "Common.h"

// Maximum number of measurements a series can hold. Defined here (rather than
// in a screen header) so the storage layer can reference it without pulling in
// display code.
#define MEASUREMENT_SERIES_MAX_SIZE 10

struct MeasuredResult
{
  double sensor0Time; // In milliseconds
  double sensor1Time; // In milliseconds

  double curtain1spanAtime; // In milliseconds
  double curtain1spanAspeed;//In meters per second
  double curtain1TotalTime; // In milliseconds

  double curtain2spanAtime;  // In milliseconds
  double curtain2spanAspeed; // In meters per second
  double curtain2TotalTime; // In milliseconds

  double slitWidthSensor0;//in mm
  double slitWidthSensor1; // in mm
  double slitWidthAverage; // in mm

  SensorType usedSensorType;
  CurtainMovement selectedCurtainMovement;
};