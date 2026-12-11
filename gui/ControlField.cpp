#include "ControlField.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {

//the field is sampled at SAMPLES_PER_SQUARE points per square edge and scaled up with bilinear filtering, which keeps
//it smooth at any size; each gaussian is separable, so a square only costs one row and one column of weights plus
//their outer product, about a million multiply-adds for a full board, and only when new values arrive
constexpr int BOARD_SIZE = 8;
constexpr int FIELD_SIZE = BOARD_SIZE * controlField::SAMPLES_PER_SQUARE;
//bigger values reach further: sigma = BASE_SIGMA * (1 + SPREAD_GROWTH * ln(1 + |value|)), in squares
//the logarithm keeps large scales (e.g. centipawns) from flooding the whole board
constexpr float BASE_SIGMA = 0.4f;
constexpr float SPREAD_GROWTH = 0.65f;
constexpr float MAX_SIGMA = 2.5f;
//the summed field is mapped to grey on a fixed scale, so absolute strength shows: share = 0.5 + 0.5 * s / (|s| + K), s = sum + tilt
//	OWNERSHIP_SCALE	K, the sum (in input units) that is halfway to full colour; the curve saturates slowly, so busy
//					middlegames keep their gradation while sparse endgames still show (middlegame sums reach ~150)
//	TILT_STRENGTH	T, uniform offset for the side that is ahead overall: tilt = T * balance (balance comes from the caller)
//					it mostly shows in quiet areas, strongly owned ones are already close to saturation
//values from several positions (e.g. along the engine's best line) can be blended before building: everything
//up to the curve is linear, so blending inputs is the same as blending fields
constexpr float OWNERSHIP_SCALE = 40.0f;
constexpr float TILT_STRENGTH = 18.0f;

} // !namespace

QImage controlField::build(const SquareValues& values, float balance) {
	std::vector<float> sums(FIELD_SIZE * FIELD_SIZE, 0.0f);	//y = 0 is rank 1
	std::array<float, FIELD_SIZE> across{};	//weights along the rank
	std::array<float, FIELD_SIZE> along{};	//weights along the file
	for (int square = 0; square < BOARD_SIZE * BOARD_SIZE; ++square) {
		const float value = static_cast<float>(values[square]);
		if (value == 0) {
			continue;
		}
		const float sigma = std::min(MAX_SIGMA, BASE_SIGMA * (1 + SPREAD_GROWTH * std::log1p(std::abs(value))));
		const float falloff = -1 / (2 * sigma * sigma);
		const float centerX = square % BOARD_SIZE + 0.5f;
		const float centerY = square / BOARD_SIZE + 0.5f;
		for (int sample = 0; sample < FIELD_SIZE; ++sample) {
			const float position = (sample + 0.5f) / SAMPLES_PER_SQUARE;
			across[sample] = value * std::exp((position - centerX) * (position - centerX) * falloff);
			along[sample] = std::exp((position - centerY) * (position - centerY) * falloff);
		}
		for (int y = 0; y < FIELD_SIZE; ++y) {
			if (along[y] < 1e-4f) {
				continue;	//far outside this gaussian
			}
			float* line = &sums[y * FIELD_SIZE];
			for (int x = 0; x < FIELD_SIZE; ++x) {
				line[x] += along[y] * across[x];
			}
		}
	}

	//0 is mid grey; the overall balance tilts the whole field towards the side that is ahead
	const float tilt = TILT_STRENGTH * balance;
	QImage field(FIELD_SIZE, FIELD_SIZE, QImage::Format_Grayscale8);
	for (int y = 0; y < FIELD_SIZE; ++y) {
		uchar* pixels = field.scanLine(FIELD_SIZE - 1 - y);	//rank 8 at the top
		for (int x = 0; x < FIELD_SIZE; ++x) {
			const float sum = sums[y * FIELD_SIZE + x] + tilt;
			const float share = 0.5f + 0.5f * sum / (std::abs(sum) + OWNERSHIP_SCALE);
			pixels[x] = static_cast<uchar>(std::lround(std::clamp(share, 0.0f, 1.0f) * 255));
		}
	}
	return field;
}
