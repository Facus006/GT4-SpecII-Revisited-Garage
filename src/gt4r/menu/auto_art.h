#pragma once

// The pictures of our own on GT Auto's pages (auto_shop.h), by path: the two buttons' and the page's small signs, drawn here.

#include "formats/tex1.h"

#include <optional>
#include <string_view>

namespace gt4r::menu {

constexpr std::string_view kAutoArt = "image/gt4r/"; // + engine, suspension, left, right, up, down, thumb, chain, chain_on, mycars, weight, cross, triangle, square, circle
std::optional<gt3r::Tex1::Image> auto_art(std::string_view path);

} // namespace gt4r::menu
