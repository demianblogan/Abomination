#pragma once

#include "Core/Files/Image.h"

#include <cstdint>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    // The smaller copies (mipmap levels) of a texture with cut-out texels: the grass, the grilles, the puddles, the flat
    // trees. The shaders keep a texel whose alpha is at least the cutoff and throw the rest away (Lit.frag). A plain
    // mipmap averages the alpha of 4 texels: a blade of grass one texel wide becomes 4 texels of alpha 0.25 on the next
    // level, below the cutoff, so far away the grass thins and vanishes, and as the camera moves its blades blink between
    // the levels. Here every level keeps as large a share of kept texels as the full picture has: its alpha is scaled
    // until that share matches (Ignacio Castaño, "Computing Alpha Mipmaps", 2010; used by The Witness). The colors are
    // averaged only over the texels that are seen (weighted by their alpha), so a blade does not take the black of the
    // empty texels around it. Needs no OpenGL, tested.

    // One mipmap level: its size and its texels (red, green, blue, alpha, a byte each, the bottom row first).
    struct MipmapLevel
    {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> pixels;
    };

    // The share of the texels of pixels (RGBA) whose alpha is at least cutoff: 0..1.
    [[nodiscard]] double CalculateAlphaCoverage(std::span<const std::uint8_t> pixels, std::uint8_t cutoff);

    // Scales the alpha of pixels (RGBA) by one number, so that as close to coverage of them as possible reach cutoff.
    void ScaleAlphaToCoverage(std::span<std::uint8_t> pixels, double coverage, std::uint8_t cutoff);

    // Every level below the full image (half its size, a quarter, ... down to 1 x 1), each made from the one before it and
    // its alpha scaled to the coverage of the image. isSRGB: the colors are sRGB, averaged in linear values (as the GPU
    // makes the mipmaps of a GL_SRGB8_ALPHA8 texture), else averaged as they are.
    [[nodiscard]] std::vector<MipmapLevel> MakeCutOutMipmaps(const Core::Image& image, bool isSRGB, std::uint8_t cutoff);

    // Gives every empty texel (alpha 0) next to seen ones their color, averaged by their alpha; its alpha stays 0. An empty
    // texel is never seen itself, but smooth filtering (see TextureFiltering) blends it into its neighbours: black, as the
    // painting tools leave it, it would draw a dark rim around every blade of grass. The texture repeats, so the texels of
    // an edge have those of the opposite one next to them. pixels: width x height texels, RGBA.
    void FillEmptyTexels(std::span<std::uint8_t> pixels, int width, int height);
}
