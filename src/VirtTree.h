/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

struct Gfx;

enum class VirtTreeBarMode {
    Windows,
    Overlay,
    Smart,
    Hidden
};

enum class VirtTreeRect {
    Row,
    Text
};

enum class VirtTreeText {
    Title,
    Label
};

enum class TreeDensity {
    Standard,
    Compact
};

struct VirtTreeSelectionChanged {
    TreeItem previous = TreeModel::kNullItem;
    TreeItem selected = TreeModel::kNullItem;
    VirtTreeSelectReason reason = VirtTreeSelectReason::Programmatic;
};

struct VirtTreeClick {
    TreeItem item = TreeModel::kNullItem;
    Point position;
    bool doubleClick = false;
};

struct VirtTreeStyle {
    TreeItem item = TreeModel::kNullItem;
    Color textColor = kColorUnset;
    Color bgColor = kColorUnset;
    bool selected = false;
    bool focused = false;
    bool hot = false;
    bool focusOutline = false;
    // the trailing label (page number); kColorUnset for textColor
    Color labelColor = kColorUnset;
    // a bar at the row's leading edge; kColorUnset for none
    Color markColor = kColorUnset;
};

#if IS_DEBUG
struct VirtTreeTestInfo {
    int scrollX = 0;
    int scrollY = 0;
    int maxX = 0;
    int maxY = 0;
    int rowCount = 0;
    int itemCount = 0;
    int selectedRow = -1;
    int contentWidth = 0;
    int measuredItems = 0;
    int viewportHeight = 0;
    u64 generation = 0;
    HWND barX = nullptr;
    HWND barY = nullptr;
    int barYState = -1;
    bool barYOwned = false;
};

struct VirtTreeTestRow {
    TreeItem item = TreeModel::kNullItem;
    int customFont = -1;
    int boldLength = -1;
    int layoutBold = -1;
    // wrapped titles: px from the title's right edge to the label column, and
    // how far the drawn title runs past its row (> 0 is clipped)
    int titleGap = -1;
    int overflow = 0;
};
#endif

struct VirtTree {
    Func1<VirtHostNativeMsg*> onNativeMsg;
    Func1<VirtTreeSelectionChanged*> onSelectionChanged;
    Func1<VirtTreeClick*> onClick;
    Func1<VirtTreeFontQuery*> onGetFont;
    Func1<VirtTreeStyle*> onGetStyle;

    ~VirtTree();
    bool Create(HWND parent, WStr className, TreeModel*, PlatformFont*, int bottomPaddingDip = 0,
                TreeDirection direction = TreeDirection::LeftToRight);
    HWND Hwnd() const;
    Rect ClientRect() const;
    PlatformFont* GetFont() const;
    int ItemHeight() const;
    VirtTreeBarMode GetMode() const;
    TreeDirection GetDirection() const;
    void SetColors(Color text, Color bg);
    void SetDirection(TreeDirection);
    void SetAccessibleName(Str);
    void SetEmptyText(Str);
    void SetBounds(Rect);
    void SetModel(TreeModel*);
    void SetFont(PlatformFont*, int dpi, int bottomPaddingDip, TreeDensity = TreeDensity::Standard);
    void SetWrapText(bool wrap);
    void Remeasure(int dpi = 0);
    bool GetItemRect(TreeItem, VirtTreeRect, Rect&);
    TreeItem GetItemAt(Point);
    TreeItemExpansion GetExpansion(TreeItem) const;
    TreeItem GetSelection() const;
    TreeItem FirstItem() const;
    VirtTreeRef MakeRef(TreeItem) const;
    bool IsCurrent(VirtTreeRef) const;
    bool IsValid(VirtTreeRef) const;
    TreeItem FirstVisible();
    TreeItem NextVisible(TreeItem);
    bool EnsureVisible(TreeItem);
    bool SelectItem(TreeItem);
    bool UpdateScrollbars();
    void Repaint();
    void SetMode(VirtTreeBarMode newMode);
    void RefreshScroll();
    void ExpandItem(TreeItem, VirtTreeExpansion, VirtTreeSelectReason = VirtTreeSelectReason::Programmatic);
    void ExpandToLevel(int level);
    void CollapseSiblings(TreeItem item);
    void ExpandAll();
    void ExpandBranch(TreeItem item, VirtTreeExpansion expansion,
                      VirtTreeSelectReason reason = VirtTreeSelectReason::Programmatic);
#if IS_DEBUG
    VirtTreeTestInfo TestInfo() const;
    VirtTreeTestRow TestRow(int row) const;
    Color TestTextColor(TreeItem);
    Color TestLabelColor(TreeItem);
    int TestTextByte(int row, int offset, VirtTreeText) const;
    bool TestMeasure();
    void SetTestAccessHooks(Func1<VirtTreeExpandEvent*>, Func0);
    void TestScrollEvent(Func0);
#endif

  private:
    struct Guard;
    VirtTreeState state;
    VirtTreeScroll scrollX;
    VirtTreeScroll scrollY;
    VirtTreeScroll reportedX;
    VirtTreeScroll reportedY;
    bool haveReportedScroll = false;
    VirtHost* host = nullptr;
    OverlayScrollbar* barX = nullptr;
    OverlayScrollbar* barY = nullptr;
    VirtTreeUiaData uiaData;
    VirtTreeUia* uia = nullptr;
    VirtTreeMsaa* msaa = nullptr;
    PlatformFont* font = nullptr;
    Str name;
    Str emptyText;
    Color textColor = kColorUnset;
    Color bgColor = kColorUnset;
    VirtTreeBarMode mode = VirtTreeBarMode::Windows;
    bool rtl = false;
    bool wrapText = false;
    int wrapWidth = -1;
    int wrapClientHeight = -1;
    // wheel movement below one pixel, kept for the next message (vertical, horizontal)
    i64 wheelRestY = 0;
    i64 wheelRestX = 0;
    int bottomPad = 0;
    int rowPadDip = 0;
    int contentDx = 0;
    int measureDpi = 0;
    VirtTreeMetrics metrics;
    u64 measureGeneration = 0;
    u64 barsGeneration = 0;
    TreeItem hotItem = TreeModel::kNullItem;
    Vec<WCHAR> search;
    u64 lastSearch = 0;
    WCHAR suppressChar = 0;
    Guard* guards = nullptr;

    void FreeAccess();
    Color PaintedBg() const;
    void GetBarSurface(Color* col);
    void Paint(VirtHostPaintEvent* ev);
    void DrawExpander(Gfx* gfx, Rect box, bool expanded, bool hot, Color color, Color bg);
    int WheelPixels(int wheel, i64* rest);
    void Message(VirtHostNativeMsg* ev);
    bool UpdateBars();
    void Scroll(UINT message, WPARAM wp);
    bool Measure(int dpi = 0);
    bool MeasureRows();
    Str Label(int node) const;
    int LabelColumn(int viewport) const;
    int LabelPad() const;
    int TitleGap() const;
    int TextWidth(int node, int viewport) const;
    void LayoutRows(int viewport);
    void Select(VirtTreeSelectEvent* ev);
    void Expand(VirtTreeExpandEvent* ev);
    void ExpandRange(int first, int end, VirtTreeExpansion, VirtTreeSelectReason = VirtTreeSelectReason::Programmatic);
    bool KeyDown(int key);
    void Search(WCHAR ch);
};
