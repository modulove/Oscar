#pragma once

#include "initialisation.h"
#include "lcd.h"
#include "UI.h"
#include "configManager.h"

class XY {
public:
	void Activate();
	void Run();
	void Capture();
	uint32_t SerialiseConfig(uint8_t** buff);
	uint32_t StoreConfig(uint8_t* buff);

	// XY mode settings
	uint16_t calibZeroPos = 9985;					// Calculated from vCalibOffset and vCalibScale (reuse osc values)

	// XY working variables
	uint16_t adcX, adcY, adcBright;					// X, Y, and brightness (if using 3 channels)
	uint16_t XYBufferX[2][lcd.drawWidth], XYBufferY[2][lcd.drawWidth];
	uint8_t xyBufferNumber = 0;					// Sample buffer being used to draw from

	bool capturing;
	uint16_t capturedSamples[2] {0, 0};
	uint8_t captureBufferNumber = 0;				// Index of capture buffer
	uint16_t capturePos = 0;						// Position in capture buffer

	bool drawing = false;
	bool uiRefresh = false;							// Set in UI class if screen has been redrawn
	uint16_t drawPos = 0;

	struct Config {
		int16_t vCalibOffsetX = -4540;
		float vCalibScaleX = 1.46f;
		int16_t vCalibOffsetY = -4540;
		float vCalibScaleY = 1.46f;
		EncoderType encModeL = HorizScale;
		EncoderType encModeR = VertScale;
		uint32_t sampleTimer = 2000;				// XY mode sample timer
		uint8_t channelX = 0;						// 0=A, 1=B, 2=C
		uint8_t channelY = 1;						// 0=A, 1=B, 2=C
		bool useBrightness = false;					// Use third channel for brightness
		uint8_t persistence = 0;					// Trace persistence: 0=off (clear), >0=on (trails)
		int8_t voltScaleX = 8;
		int8_t voltScaleY = 8;
		bool connectDots = true;					// Draw lines between points
	} cfg;

	ConfigSaver configSaver = {
		.settingsAddress = &cfg,
		.settingsSize = sizeof(cfg),
		.validateSettings = nullptr
	};

private:
	void ClearScreen();
	void DrawPoint(uint16_t x, uint16_t y, RGBColour colour);
	uint16_t CalcXPos(const uint16_t& rawValue);
	uint16_t CalcYPos(const uint16_t& rawValue);

	static constexpr uint32_t textOffsetTop = 11;	// Offset for labels at top of screen
	static constexpr uint32_t textOffsetLeft = 27;
	static constexpr uint32_t textOffsetRight = 250;

	uint8_t drawBufferNumber = 0;
	int8_t oldVoltScaleX = 0, oldVoltScaleY = 0;	// To limit redraws of voltage information

	uint16_t prevX = lcd.drawWidth / 2;				// Previous point for line drawing
	uint16_t prevY = lcd.drawHeight / 2;

	// Note: Full persistence buffer would be 69KB (too large for RAM)
	// Instead, we use a simpler approach: don't clear screen between frames
	// when persistence > 0, creating a natural trail effect
};

extern XY xy;
