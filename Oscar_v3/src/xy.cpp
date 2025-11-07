#include "xy.h"
#include "ui.h"
#include "osc.h"
#include <cstdio>

// XY instance is declared in main.cpp

void XY::Activate()
{
	xy.capturing = false;
	xy.drawing = false;
	xy.capturePos = 0;
	xy.drawPos = 0;

	// Clear screen once at activation
	ClearScreen();

	// No UI labels in XY mode - cleaner display, no flickering

	SetSampleTimer(std::max(xy.cfg.sampleTimer, minSampleTimer));
}

void XY::ClearScreen()
{
	// Clear the screen
	lcd.ScreenFill(RGBColour::Black);
}

void XY::Capture()
{
	// Read ADC values for X and Y channels
	switch (cfg.channelX) {
		case 0: adcX = adc.ChannelSummed(channelA); break;
		case 1: adcX = adc.ChannelSummed(channelB); break;
		case 2: adcX = adc.ChannelSummed(channelC); break;
	}

	switch (cfg.channelY) {
		case 0: adcY = adc.ChannelSummed(channelA); break;
		case 1: adcY = adc.ChannelSummed(channelB); break;
		case 2: adcY = adc.ChannelSummed(channelC); break;
	}

	// Store in circular buffer for persistence effect
	XYBufferX[0][capturePos] = adcX;
	XYBufferY[0][capturePos] = adcY;

	capturePos++;
	if (capturePos >= lcd.drawWidth) {
		capturePos = 0;
	}
}

void XY::Run()
{
	// Simple approach: clear screen periodically and draw all samples
	static uint32_t lastClear = 0;

	// Clear screen every 100ms for smooth animation
	if ((SysTickVal - lastClear) > 100) {
		lcd.ScreenFill(RGBColour::Black);
		// No UI labels - cleaner display, no flickering
		lastClear = SysTickVal;
	}

	// Draw all sample points
	for (uint16_t i = 0; i < lcd.drawWidth; i++) {
		uint16_t xPos = CalcXPos(XYBufferX[0][i]);
		uint16_t yPos = CalcYPos(XYBufferY[0][i]);

		// Draw bright green pixel
		lcd.DrawPixel(xPos, yPos, RGBColour::Green);
	}
}

void XY::DrawPoint(uint16_t x, uint16_t y, RGBColour colour)
{
	// Draw a point with optional brightness
	lcd.DrawPixel(x, y, colour);

	// Draw a slightly larger point for better visibility
	RGBColour dimColour = colour.DarkenColour(20);
	if (x > 0) lcd.DrawPixel(x - 1, y, dimColour);
	if (x < lcd.drawWidth - 1) lcd.DrawPixel(x + 1, y, dimColour);
	if (y > 0) lcd.DrawPixel(x, y - 1, dimColour);
	if (y < lcd.drawHeight - 1) lcd.DrawPixel(x, y + 1, dimColour);
}

uint16_t XY::CalcXPos(const uint16_t& rawValue)
{
	// Center the signal and scale to fill the screen with margin
	// ADC midpoint is 8192 (0V), full range is ±5V
	int32_t centered = static_cast<int32_t>(rawValue) - 8192;  // Center around 0

	// Apply voltage scale multiplier and add 40% margin (use 60% of screen width)
	// voltScaleX=8 means ±5V fills 60% of screen
	// voltScaleX=4 means ±2.5V fills 60% of screen (zoom in)
	// voltScaleX=16 means ±10V fills 60% of screen (zoom out)
	int32_t scaled = (centered * lcd.drawWidth * 8 * 3) / (16384 * cfg.voltScaleX * 5);  // 3/5 = 60%
	int32_t xPos = (lcd.drawWidth / 2) + scaled;

	return static_cast<uint16_t>(std::clamp(xPos, static_cast<int32_t>(0), static_cast<int32_t>(lcd.drawWidth - 1)));
}

uint16_t XY::CalcYPos(const uint16_t& rawValue)
{
	// Center the signal and scale to fill the screen with margin
	// ADC midpoint is 8192 (0V), full range is ±5V
	int32_t centered = static_cast<int32_t>(rawValue) - 8192;  // Center around 0

	// Apply voltage scale multiplier and add 40% margin (use 60% of screen height)
	// voltScaleY=8 means ±5V fills 60% of screen
	// voltScaleY=4 means ±2.5V fills 60% of screen (zoom in)
	// voltScaleY=16 means ±10V fills 60% of screen (zoom out)
	int32_t scaled = (centered * lcd.drawHeight * 8 * 3) / (16384 * cfg.voltScaleY * 5);  // 3/5 = 60%
	int32_t yPos = (lcd.drawHeight / 2) - scaled;  // Invert Y axis (screen Y increases downward)

	return static_cast<uint16_t>(std::clamp(yPos, static_cast<int32_t>(0), static_cast<int32_t>(lcd.drawHeight - 1)));
}

uint32_t XY::SerialiseConfig(uint8_t** buff)
{
	*buff = reinterpret_cast<uint8_t*>(&cfg);
	return sizeof(cfg);
}

uint32_t XY::StoreConfig(uint8_t* buff)
{
	memcpy(&cfg, buff, sizeof(cfg));
	return sizeof(cfg);
}
