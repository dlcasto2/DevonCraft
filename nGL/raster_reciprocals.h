#ifndef NGL_RASTER_RECIPROCALS_H
#define NGL_RASTER_RECIPROCALS_H

#include <cstdint>

// Build the table at compile time without C++14 constexpr loops (the
// calculator Makefile builds this code as C++11).
namespace ngl_raster
{
template<unsigned... I> struct Indices {};
template<unsigned N, unsigned... I> struct MakeIndices : MakeIndices<N - 1, N - 1, I...> {};
template<unsigned... I> struct MakeIndices<0, I...> { using Type = Indices<I...>; };

struct WidthReciprocal
{
    int32_t q16;
    int32_t q24;
};

template<unsigned... I>
struct WidthReciprocals
{
    static constexpr WidthReciprocal values[] = {
        { (1 << 16) / (I + 1), (1 << 24) / (I + 1) }...
    };
};

template<unsigned... I>
constexpr WidthReciprocal WidthReciprocals<I...>::values[];

template<unsigned... I>
inline WidthReciprocal positiveWidthReciprocal(int width, Indices<I...>)
{
    if(static_cast<unsigned>(width - 1) < sizeof...(I))
        return WidthReciprocals<I...>::values[width - 1];
    // Keep the normal result if clipping or a custom renderer supplies a
    // width outside the screen bounds.
    return { (1 << 16) / width, (1 << 24) / width };
}

inline WidthReciprocal widthReciprocal(int width)
{
    const auto r = positiveWidthReciprocal(width < 0 ? -width : width,
        MakeIndices<SCREEN_WIDTH>::Type{});
    // Restore truncation toward zero for right-to-left edge interpolation.
    return width < 0 ? WidthReciprocal{-r.q16, -r.q24} : r;
}
}

#endif
