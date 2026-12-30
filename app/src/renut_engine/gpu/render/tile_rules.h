/**
 * @file    gpu/render/tile_rules.h
 * @brief   Port 546 (fnxf_xiii-2, 2026-11-10; hardened): which one-tile draws keep screen coordinates
 *          (render/draw.cpp ComputeViewportSlow). Checked by tools/tests/tile_rules_test.cpp.
 *
 * A draw predicated to one tile is moved by its tile's corner when it is in the tile's own coordinates (N&B's per-tile
 * command buffers). With the viewport transform off altogether (PA_CL_VTE_CNTL bits 0-3 all 0) its positions are window
 * coordinates, which the 360 GPU's per-tile window offset already places: it is never moved.
 */
#pragma once

#include <cstdint>

namespace renut::gpu {

// The draw's positions are window (screen) coordinates by the transform being off: one tile, not already taken as
// screen-wide, the key on, and VTE's x / y scale and offset bits all clear (other VTE bits do not matter).
constexpr bool TileWindowCoords(bool one_tile, bool screen_wide, bool key_on, uint32_t vte) {
  return one_tile && !screen_wide && key_on && (vte & 0x0Fu) == 0;
}

// ffxiii2-nx (2026-11-04, ported 2026-12-29): while tiling, FF XIII-2 resolves each tile itself with the source rect in the
// tile's own EDRAM coordinates ((0,0)-(640,720) for both tiles) and the destination point at the tile's corner. The host
// keeps the whole screen in one target, so the rect is moved to its tile: the one the resolve is predicated to
// ('only_tile', -1: none), or else the one whose corner is the destination point and whose size the rect fits in.
template <typename Rect>
constexpr bool MoveResolveToTile(const Rect *tiles, uint32_t count, int32_t only_tile, int32_t dest_x, int32_t dest_y,
                                 Rect &source) {
  if (count < 2 || source.x1 != 0 || source.y1 != 0)
    return false;
  int32_t tile = only_tile;
  for (uint32_t i = 0; tile < 0 && i < count; ++i) {
    if (tiles[i].x1 == dest_x && tiles[i].y1 == dest_y && source.x2 <= tiles[i].x2 - tiles[i].x1)
      tile = int32_t(i);
  }
  if (tile < 0 || uint32_t(tile) >= count || (tiles[tile].x1 == 0 && tiles[tile].y1 == 0))
    return false;
  source = Rect{tiles[tile].x1, tiles[tile].y1, source.x2 + tiles[tile].x1, source.y2 + tiles[tile].y1};
  return true;
}

}  // namespace renut::gpu
