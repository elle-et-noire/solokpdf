/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include "gui/UIModels.h"
#include "gui/PlatformFont.h"
#include "gui/win/VirtTreeState.h"
#include "gui/win/VirtTreeMetrics.h"

VirtTreeMetrics::~VirtTreeMetrics() {
    for (Str label : labels) str::Free(label);
}

// Forget every measurement, e.g. for a new model, font or DPI.
void VirtTreeMetrics::Reset(int nodeCount) {
    VecResize(widths, nodeCount);
    VecResize(fonts, nodeCount);
    VecResize(boldStarts, nodeCount);
    VecResize(boldLengths, nodeCount);
    VecResize(layoutBold, nodeCount);
    VecResize(measured, nodeCount);
    for (u8& m : measured) m = 0;
    for (Str label : labels) str::Free(label);
    VecReset(labels);
    labelWidth = 0;
    extent = 0;
}

void VirtTreeMetrics::SetLabel(int node, Str text, int width) {
    if (len(text) == 0) return;
    if (len(labels) == 0 && !VecResize(labels, len(measured))) return;
    labels[node] = str::Dup(text);
    labelWidth = std::max(labelWidth, width);
}

void VirtTreeMetrics::UpdateExtent(const VirtTreeState& state, int rowDy) {
    extent = 0;
    for (int index : state.rows) {
        const VirtTreeNode& node = state.nodes[index];
        i64 dx = (i64)widths[index] + ((i64)node.depth + 2) * rowDy;
        extent = std::max(extent, (int)std::min(dx, (i64)INT_MAX));
    }
}
