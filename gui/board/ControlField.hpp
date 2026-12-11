#ifndef CONTROLFIELD_HPP
#define CONTROLFIELD_HPP

#include <QImage>

#include "GuiTypes.hpp"

//board control as a smooth field: every square spreads its value as a gaussian around its center, the summed field
//is mapped to grey on a fixed scale, mid grey (128) = nobody's, brighter = white's, darker = black's
//balance tilts the whole field towards the side that is ahead overall (0 = even, about +-1 = clearly winning)
//the image is grayscale, rank 8 at the top, SAMPLES_PER_SQUARE pixels per square edge; the board lays it over its squares
namespace controlField {

constexpr int SAMPLES_PER_SQUARE = 16;

QImage build(const SquareValues& values, float balance);

} // !namespace controlField

#endif
