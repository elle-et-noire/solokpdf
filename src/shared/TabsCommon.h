/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- shared by TabsCommon.cpp and each app's Tabs.cpp ---

void CloseWindowIfNoDocuments(MainWindow* win);

struct TabLabel {
    Str path;
    Str title;
};

Str TabLabelTemp(const Vec<TabLabel>& labels, int idx);
