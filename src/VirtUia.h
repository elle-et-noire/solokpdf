/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- UI Automation for the virtual controls of one HWND ---
//
//   HWND (its own provider: name, window)
//     +-- fragment root, hosted by the HWND
//           +-- Button / Toggle / List / ComboBox / Edit / Text
//                 +-- ListItem, a row's control ...
//
// Nodes are collected anew for each request, so they always match the screen.

// one element; strings are temp-allocated
struct VirtUiaNode {
    VirtUiaRole role = VirtUiaRole::Button;
    Str name;
    Str status;
    // ComboBox / Edit: the value shown
    Str value;
    // window coords; empty when scrolled out of view
    Rect rect;
    // index of the parent node; -1: the root
    int parent = -1;
    // Toggle: on; ListItem: selected
    bool on = false;
    bool enabled = true;
    bool focused = false;
    // what the node stands for: a control, an item of it and a part of the item
    VirtCtrl* ctrl = nullptr;
    int item = -1;
    int part = 0;
};

struct VirtUiaRootProvider;

// a VirtRoot's UI Automation elements; owned by the root (VirtRoot::uia)
struct VirtUiaSource {
    VirtRoot* root = nullptr;
    VirtUiaRootProvider* provider = nullptr;

    virtual ~VirtUiaSource();
    virtual void ListItems(VirtListBox* list, int parent, Vec<VirtUiaNode>& out);
    virtual void Activate(const VirtUiaNode& node);
};

void InitVirtUia();
void EnableVirtUia(VirtRoot* root, VirtUiaSource* src = nullptr);
void CollectVirtUiaNodes(VirtUiaSource* src, Vec<VirtUiaNode>& out);
void AnnounceWindowStatus(VirtRoot* root, Str message, Str activity);
