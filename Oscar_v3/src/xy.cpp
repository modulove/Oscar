#include "xy.h"
#include "ui.h"
#include "osc.h"

XY xy;

void XY::Activate()
{
	xy.capturing = false;
	xy.drawing = false;
	xy.capturePos = 0;
	xy.drawPos = 0;

	// Clear persistence buffer
	ClearScreen();

	SetSampleTimer(std::max(xy.cfg.sampleTimer, minSampleTimer));
}

void XY::ClearScreen()
{
	// Clear the persistence buffer
	memset(persistenceBuffer, 0, sizeof(persistenceBuffer));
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

	// Optional: Read brightness channel (if not used for X or Y)
	if (cfg.useBrightness) {
		// Use the remaining channel for brightness
		uint8_t brightCh = (cfg.channelX != 0 && cfg.channelY != 0) ? 0 :
		                   (cfg.channelX != 1 && cfg.channelY != 1) ? 1 : 2;
		switch (brightCh) {
			case 0: adcBright = adc.ChannelSummed(channelA); break;
			case 1: adcBright = adc.ChannelSummed(channelB); break;
			case 2: adcBright = adc.ChannelSummed(channelC); break;
		}
	}

	// Check if we should start capturing
	if (!capturing && (!drawing || captureBufferNumber != xyBufferNumber)) {
		capturing = true;
		capturePos = 0;
		capturedSamples[captureBufferNumber] = 0;
	}

	// If capturing, check if write buffer is full and switch to next buffer if so
	if (capturing && capturedSamples[captureBufferNumber] == lcd.drawWidth - 1) {
		captureBufferNumber = captureBufferNumber == 1 ? 0 : 1;
		capturing = false;
	}

	// Store current readings in buffer
	if (capturing || !drawing || captureBufferNumber != xyBufferNumber) {
		XYBufferX[captureBufferNumber][capturePos] = adcX;
		XYBufferY[captureBufferNumber][capturePos] = adcY;

		if (capturePos == lcd.drawWidth - 1) {
			capturePos = 0;
		} else {
			++capturePos;
		}

		capturedSamples[captureBufferNumber]++;
	}
}

void XY::Run()
{
	// Check if we should start drawing
	if (!drawing && capturing) {
		debugPin.SetHigh();
		xyBufferNumber = captureBufferNumber;
		drawing = true;
		drawPos = 0;

		// Apply persistence/decay effect
		if (cfg.persistence > 0) {
			for (uint16_t x = 0; x < lcd.drawWidth; ++x) {
				for (uint16_t y = 0; y < lcd.drawHeight; ++y) {
					if (persistenceBuffer[x][y] > 0) {
						// Decay based on persistence setting
						uint8_t decay = (10 - cfg.persistence);
						if (persistenceBuffer[x][y] > decay) {
							persistenceBuffer[x][y] -= decay;
							// Redraw faded pixel
							uint8_t brightness = persistenceBuffer[x][y];
							RGBColour colour(RGBColour::Green);
							colour = colour.DarkenColour(63 - (brightness / 4));
							lcd.DrawPixel(x, y, colour);
						} else {
							persistenceBuffer[x][y] = 0;
							lcd.DrawPixel(x, y, RGBColour::Black);
						}
					}
				}
			}
		}
	}

	// Draw samples
	if (drawing && (xyBufferNumber != captureBufferNumber || capturedSamples[captureBufferNumber] >= drawPos)) {

		// Calculate X and Y positions from ADC values
		uint16_t xPos = CalcXPos(XYBufferX[xyBufferNumber][drawPos]);
		uint16_t yPos = CalcYPos(XYBufferY[xyBufferNumber][drawPos]);

		// Clamp to screen bounds
		xPos = std::clamp(xPos, (uint16_t)0, (uint16_t)(lcd.drawWidth - 1));
		yPos = std::clamp(yPos, (uint16_t)0, (uint16_t)(lcd.drawHeight - 1));

		// Draw line from previous point if enabled
		if (cfg.connectDots && drawPos > 0) {
			lcd.DrawLine(prevX, prevY, xPos, yPos, RGBColour::Green);

			// Update persistence buffer along the line
			if (cfg.persistence > 0) {
				// Simple line algorithm for persistence buffer
				int dx = abs((int)xPos - (int)prevX);
				int dy = abs((int)yPos - (int)prevY);
				int sx = prevX < xPos ? 1 : -1;
				int sy = prevY < yPos ? 1 : -1;
				int err = dx - dy;

				int x = prevX, y = prevY;
				while (true) {
					if (x >= 0 && x < lcd.drawWidth && y >= 0 && y < lcd.drawHeight) {
						persistenceBuffer[x][y] = 255;
					}
					if (x == xPos && y == yPos) break;
					int e2 = 2 * err;
					if (e2 > -dy) { err -= dy; x += sx; }
					if (e2 < dx) { err += dx; y += sy; }
				}
			}
		} else {
			// Draw individual point
			DrawPoint(xPos, yPos, RGBColour::Green);
			if (cfg.persistence > 0) {
				persistenceBuffer[xPos][yPos] = 255;
			}
		}

		prevX = xPos;
		prevY = yPos;

		++drawPos;
		if (drawPos == lcd.drawWidth) {
			drawing = false;
			debugPin.SetLow();
		}

		// Draw labels on first pass
		if (drawPos == 1) {
			// Draw voltage scale labels
			if (oldVoltScaleX != cfg.voltScaleX || oldVoltScaleY != cfg.voltScaleY || uiRefresh) {
				lcd.DrawString(0, 1, ui.IntToString(cfg.voltScaleX) + "v ", lcd.Font_Small, RGBColour::Grey, RGBColour::Black);
				lcd.DrawString(0, lcd.drawHeight - 10, "-" + ui.IntToString(cfg.voltScaleX) + "v ", lcd.Font_Small, RGBColour::Grey, RGBColour::Black);
				oldVoltScaleX = cfg.voltScaleX;
				oldVoltScaleY = cfg.voltScaleY;
				uiRefresh = false;
			}

			// Draw mode indicator
			lcd.DrawString(textOffsetRight, 1, "XY Mode    ", lcd.Font_Small, RGBColour::White, RGBColour::Black);
		}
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
	// Calculate X position from ADC value
	// Map ADC range (0-16384 summed) to screen width
	const float xOffset = (((static_cast<float>(rawValue * cfg.vCalibScaleX + cfg.vCalibOffsetX) / (4.0f * 4096.0f) - 0.5f) * (8.0f / cfg.voltScaleX)) + 0.5f) * lcd.drawWidth;
	return std::clamp(xOffset, 0.0f, static_cast<float>(lcd.drawWidth - 1));
}

uint16_t XY::CalcYPos(const uint16_t& rawValue)
{
	// Calculate Y position from ADC value (inverted for screen coordinates)
	const float yOffset = (((static_cast<float>(rawValue * cfg.vCalibScaleY + cfg.vCalibOffsetY) / (4.0f * 4096.0f) - 0.5f) * (8.0f / cfg.voltScaleY)) + 0.5f) * lcd.drawHeight;
	return std::clamp(yOffset, 0.0f, static_cast<float>(lcd.drawHeight - 1));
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
