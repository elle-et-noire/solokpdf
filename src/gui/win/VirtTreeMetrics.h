/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

struct VirtTreeFontQuery {
    TreeItem item = TreeModel::kNullItem;
    PlatformFont* font = nullptr;
    int dpi = 0;
    int boldStart = -1;
    int boldLength = 0;
    PlatformFont* boldFont = nullptr;
    Str trailingLabel;
};

// Per node, valid only where measured is set: nodes are measured when they first become rows.
struct VirtTreeMetrics {
    Vec<int> widths;
    Vec<PlatformFont*> fonts;
    Vec<int> boldStarts;
    Vec<int> boldLengths;
    Vec<u8> layoutBold;
    Vec<u8> measured;
    Vec<Str> labels;
    int labelWidth = 0;
    int extent = 0;

    ~VirtTreeMetrics();
    void Reset(int nodeCount);
    void SetLabel(int node, Str text, int width);
    void UpdateExtent(const VirtTreeState&, int rowDy);
};
