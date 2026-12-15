/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include <uiautomation.h>
#include <oleacc.h>
#include "base/Win.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/VirtCtrl.h"
#include "uia/Common.h"
#include "Translations.h"
#include "VirtUia.h"

extern bool (*gVirtUiaGetObject)(VirtRoot*, WPARAM, LPARAM, LRESULT&);
extern void (*gVirtUiaFree)(VirtRoot*);
extern void (*gVirtUiaChanged)(VirtCtrl*, VirtUiaChange, int);
static void HwndSetUiaNameImpl(HWND hwnd, Str name);

struct VirtUiaRootProvider : IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot {
    AtomicInt refs = 1;
    // null once the root is gone: every call then fails
    VirtUiaSource* src = nullptr;
    HWND hwnd = nullptr;

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return AtomicIntInc(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        return ComRelease(&refs, [this] { delete this; });
    }

    // IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override { return UiaProviderOptions(out); }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown** out) override { return UiaReturnNull(out); }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID, VARIANT*) override;
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override;

    // IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection, IRawElementProviderFragment**) override;
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** out) override { return UiaReturnNull(out); }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect*) override;
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out) override { return UiaReturnNull(out); }
    HRESULT STDMETHODCALLTYPE SetFocus() override;
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out) override {
        return UiaRootFragmentRoot(src ? this : nullptr, out);
    }

    // IRawElementProviderFragmentRoot
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double, double, IRawElementProviderFragment**) override;
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment**) override;

    HRESULT Node(const Vec<VirtUiaNode>& nodes, int idx, IRawElementProviderFragment** out);
};

// an element stands for (ctrl, item, part) and finds its node again on each call
struct VirtUiaElem : IRawElementProviderSimple,
                     IRawElementProviderFragment,
                     IInvokeProvider,
                     IToggleProvider,
                     IValueProvider,
                     ISelectionItemProvider {
    AtomicInt refs = 1;
    VirtUiaRootProvider* root = nullptr;
    VirtCtrl* ctrl = nullptr;
    int item = -1;
    int part = 0;

    VirtUiaElem(VirtUiaRootProvider* root, const VirtUiaNode& n)
        : root(root), ctrl(n.ctrl), item(n.item), part(n.part) {
        root->AddRef();
    }
    virtual ~VirtUiaElem() { root->Release(); }

    // the node's index in `nodes`, collected anew; -1: it is gone
    int Find(Vec<VirtUiaNode>& nodes);

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return AtomicIntInc(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        return ComRelease(&refs, [this] { delete this; });
    }

    // IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override { return UiaProviderOptions(out); }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown**) override;
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID, VARIANT*) override;
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override {
        return UiaReturnNull(out);
    }

    // IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection, IRawElementProviderFragment**) override;
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY**) override;
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect*) override;
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out) override { return UiaReturnNull(out); }
    HRESULT STDMETHODCALLTYPE SetFocus() override;
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out) override {
        return UiaRootFragmentRoot(root->src ? root : nullptr, out);
    }

    // IInvokeProvider
    HRESULT STDMETHODCALLTYPE Invoke() override { return Activate(); }

    // IToggleProvider
    HRESULT STDMETHODCALLTYPE Toggle() override { return Activate(); }
    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState*) override;

    // IValueProvider: read-only, the control's own editor changes it
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR) override { return UIA_E_INVALIDOPERATION; }
    HRESULT STDMETHODCALLTYPE get_Value(BSTR*) override;
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* out) override;

    // ISelectionItemProvider
    HRESULT STDMETHODCALLTYPE Select() override { return Activate(); }
    HRESULT STDMETHODCALLTYPE AddToSelection() override { return Activate(); }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }
    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL*) override;
    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple**) override;

    HRESULT Activate();
};

static bool IsChildWindow(HWND hwnd) {
    return (GetWindowLongW(hwnd, GWL_STYLE) & WS_CHILD) != 0;
}

static UiaRect ScreenRect(HWND hwnd, Rect r) {
    if (r.IsEmpty()) {
        return {};
    }
    Point pt = HwndClientToScreen(hwnd, {r.x, r.y});
    return {(double)pt.x, (double)pt.y, (double)r.dx, (double)r.dy};
}

static HRESULT SetBstr(VARIANT* out, Str s) {
    WStr ws = ToWStrTemp(s);
    out->vt = VT_BSTR;
    out->bstrVal = SysAllocStringLen(ws.s, len(ws));
    return out->bstrVal ? S_OK : E_OUTOFMEMORY;
}

static void SetBool(VARIANT* out, bool v) {
    out->vt = VT_BOOL;
    out->boolVal = v ? VARIANT_TRUE : VARIANT_FALSE;
}

static int ControlTypeOf(VirtUiaRole role) {
    switch (role) {
        case VirtUiaRole::Toggle:
            return UIA_CheckBoxControlTypeId;
        case VirtUiaRole::List:
            return UIA_ListControlTypeId;
        case VirtUiaRole::ListItem:
            return UIA_ListItemControlTypeId;
        case VirtUiaRole::ComboBox:
            return UIA_ComboBoxControlTypeId;
        case VirtUiaRole::Edit:
            return UIA_EditControlTypeId;
        case VirtUiaRole::Text:
            return UIA_TextControlTypeId;
        case VirtUiaRole::Tab:
            return UIA_TabControlTypeId;
        case VirtUiaRole::TabItem:
            return UIA_TabItemControlTypeId;
        default:
            return UIA_ButtonControlTypeId;
    }
}

//--- collecting the nodes

// the name a control shows or says: set for UIA, its text, else its tooltip
static Str CtrlName(VirtCtrl* w) {
    Str name = w->UiaName();
    if (len(name) > 0) {
        return name;
    }
    VirtText* text = AsVirtText(w);
    if (text && len(text->s) > 0) {
        return text->s;
    }
    if (len(w->tooltip) > 0) {
        return w->tooltip;
    }
    if (w->onGetTooltip.IsValid()) {
        VirtTooltipEvent ev{.w = w};
        w->onGetTooltip.Call(&ev);
        if (len(ev.tip) > 0) {
            return ev.tip;
        }
    }
    // a ✕ says what it does
    return AsVirtCloseButton(w) ? Tr("Close") : Str();
}

// the element a control is: its role, a toggle, else a button when a click does something
static VirtUiaRole CtrlRole(VirtCtrl* w) {
    VirtIconButton* ib = AsVirtIconButton(w);
    if (w->uiaRole == VirtUiaRole::Hidden) {
        return VirtUiaRole::None;
    }
    if (ib && ib->isToggle) {
        return VirtUiaRole::Toggle;
    }
    if (w->uiaRole != VirtUiaRole::None) {
        return w->uiaRole;
    }
    return w->onClick.IsValid() ? VirtUiaRole::Button : VirtUiaRole::None;
}

// part of the window a control is seen in: a scrolled box cuts it
static void CollectLayout(VirtUiaSource* src, ILayout* l, int parent, Rect clip, Vec<VirtUiaNode>& out);

static void CollectCtrl(VirtUiaSource* src, VirtCtrl* w, int parent, Rect clip, Vec<VirtUiaNode>& out) {
    if (!w->IsVisible()) {
        return;
    }
    Rect r = w->BoundsInWindow().Intersect(clip);
    if (w->HasFlag(vwfClipChildren)) {
        clip = r;
    }

    int self = parent;
    VirtUiaRole role = CtrlRole(w);
    if (role != VirtUiaRole::None) {
        VirtUiaNode n;
        n.role = role;
        n.ctrl = w;
        n.parent = parent;
        n.name = CtrlName(w);
        n.rect = r;
        n.enabled = w->IsEnabled();
        n.focused = src->root->focused == w && ::GetFocus() == src->root->hwnd;
        n.on = w->UiaIsOn();
        self = len(out);
        VecAppend(out, n);
        if (n.role == VirtUiaRole::List) {
            auto* list = (VirtListBox*)w;
            out[self].status = list->UiaItemStatus(-1);
            src->ListItems(list, self, out);
            return;
        }
    }
    if (w->HasFlag(vwfPaintsOwnChildren)) {
        return;
    }
    int n = w->LayoutChildCount();
    for (int i = 0; i < n; i++) {
        CollectLayout(src, w->LayoutChildAt(i), self, clip, out);
    }
}

static void CollectLayout(VirtUiaSource* src, ILayout* l, int parent, Rect clip, Vec<VirtUiaNode>& out) {
    if (!l) {
        return;
    }
    VirtCtrl* w = l->AsVirtCtrl();
    if (w) {
        CollectCtrl(src, w, parent, clip, out);
        return;
    }
    int n = l->LayoutChildCount();
    for (int i = 0; i < n; i++) {
        CollectLayout(src, l->LayoutChildAt(i), parent, clip, out);
    }
}

// parents come before their children, so the last node that holds a point is the deepest
void CollectVirtUiaNodes(VirtUiaSource* src, Vec<VirtUiaNode>& out) {
    VecReset(out);
    if (!src || !src->root) {
        return;
    }
    Rect clip = HwndClientRect(src->root->hwnd);
    for (VirtCtrl* w : src->root->tops) {
        CollectCtrl(src, w, -1, clip, out);
    }
}

VirtUiaSource::~VirtUiaSource() {
    if (root) {
        root->uia = nullptr;
    }
    if (!provider) {
        return;
    }
    provider->src = nullptr;
    // clears UIA's link for the hwnd (pairs with WM_GETOBJECT); clients that
    // hold elements get UIA_E_ELEMENTNOTAVAILABLE
    UiaReturnRawElementProvider(provider->hwnd, 0, 0, nullptr);
    HMODULE uiaDll = GetModuleHandleW(L"UIAutomationCore.dll");
    if (uiaDll) {
        using PFN = HRESULT(WINAPI*)(IRawElementProviderSimple*);
        auto disconnect = (PFN)GetProcAddress(uiaDll, "UiaDisconnectProvider");
        if (disconnect) {
            disconnect(provider);
        }
    }
    provider->Release();
    provider = nullptr;
}

// a list's items: the model's strings
void VirtUiaSource::ListItems(VirtListBox* list, int parent, Vec<VirtUiaNode>& out) {
    int n = list->ItemsCount();
    for (int i = 0; i < n; i++) {
        VirtUiaNode node;
        node.role = VirtUiaRole::ListItem;
        node.ctrl = list;
        node.item = i;
        node.parent = parent;
        node.name = list->model->Item(i);
        node.status = list->UiaItemStatus(i);
        node.rect = list->ItemRect(i);
        node.on = list->IsSelected(i);
        node.enabled = list->IsEnabled();
        node.focused = i == list->GetCurrentSelection() && out[parent].focused;
        if (node.focused) {
            out[parent].focused = false;
        }
        VecAppend(out, node);
    }
}

// Invoke / Toggle / Select: a click on the control, or selecting the item
void VirtUiaSource::Activate(const VirtUiaNode& node) {
    VirtCtrl* w = node.ctrl;
    if (node.role == VirtUiaRole::ListItem) {
        auto* list = (VirtListBox*)w;
        if (list->GetCurrentSelection() == node.item && list->IsSelected(node.item) &&
            (!list->multiSelect || list->SelectedCount() == 1)) {
            return;
        }
        list->SetCurrentSelection(node.item);
        list->EnsureVisible(node.item);
        if (list->onSelectionChanged.IsValid()) {
            list->onSelectionChanged.Call();
        }
        return;
    }
    w->UiaActivate();
}

static VirtUiaRootProvider* UiaProviderForRoot(VirtRoot* root) {
    EnableVirtUia(root);
    VirtUiaSource* src = root->uia;
    if (!src->provider) {
        src->provider = new VirtUiaRootProvider();
        src->provider->src = src;
        src->provider->hwnd = root->hwnd;
    }
    return src->provider;
}

static bool VirtUiaGetObject(VirtRoot* root, WPARAM wp, LPARAM lp, LRESULT& res) {
    if ((LONG)lp != UiaRootObjectId) {
        return false;
    }
    res = UiaReturnRawElementProvider(root->hwnd, wp, lp, UiaProviderForRoot(root));
    return true;
}

static void VirtUiaFree(VirtRoot* root) {
    delete root->uia;
}

static void VirtUiaChanged(VirtCtrl* control, VirtUiaChange change, int detail) {
    VirtRoot* root = control->root;
    if (!IsWindowVisible(root->hwnd) || !UiaClientsAreListening()) {
        return;
    }
    for (VirtCtrl* parent = control; parent; parent = parent->parent) {
        if (!parent->IsVisible()) {
            return;
        }
    }
    VirtUiaRole role = CtrlRole(control);
    if (role == VirtUiaRole::None) {
        return;
    }
    auto* provider = UiaProviderForRoot(root);
    if (change == VirtUiaChange::Focus) {
        IRawElementProviderFragment* focus = nullptr;
        provider->GetFocus(&focus);
        if (focus) {
            IRawElementProviderSimple* element = nullptr;
            if (SUCCEEDED(focus->QueryInterface(IID_PPV_ARGS(&element)))) {
                UiaRaiseAutomationEvent(element, UIA_AutomationFocusChangedEventId);
                element->Release();
            }
            focus->Release();
        }
        return;
    }

    VirtUiaNode node;
    node.ctrl = control;
    node.item = detail;
    auto* element = new VirtUiaElem(provider, node);
    if (change == VirtUiaChange::Selected || change == VirtUiaChange::SelectionInvalidated) {
        EVENTID event = change == VirtUiaChange::Selected ? UIA_SelectionItem_ElementSelectedEventId
                                                          : UIA_Selection_InvalidatedEventId;
        UiaRaiseAutomationEvent(element, event);
    } else {
        VARIANT oldValue{}, newValue{};
        PROPERTYID id = UIA_IsEnabledPropertyId;
        if (change == VirtUiaChange::Enabled) {
            SetBool(&newValue, control->IsEnabled());
            SetBool(&oldValue, !control->IsEnabled());
        } else {
            id = UIA_ToggleToggleStatePropertyId;
            bool on = control->UiaIsOn();
            oldValue.vt = newValue.vt = VT_I4;
            oldValue.lVal = on ? ToggleState_Off : ToggleState_On;
            newValue.lVal = on ? ToggleState_On : ToggleState_Off;
        }
        UiaRaiseAutomationPropertyChangedEvent(element, id, oldValue, newValue);
    }
    element->Release();
}

// every VirtRoot's controls are UI Automation elements, from the first request on
void InitVirtUia() {
    gVirtUiaGetObject = VirtUiaGetObject;
    gVirtUiaFree = VirtUiaFree;
    gVirtUiaChanged = VirtUiaChanged;
    gHwndSetUiaName = HwndSetUiaNameImpl;
}

// Report a completed operation without moving keyboard focus.
void AnnounceWindowStatus(VirtRoot* root, Str message, Str activity) {
    if (!root || !IsWindowVisible(root->hwnd) || !UiaClientsAreListening()) {
        return;
    }
    auto uia = GetModuleHandleW(L"UIAutomationCore.dll");
    auto raise = (decltype(&UiaRaiseNotificationEvent))GetProcAddress(uia, "UiaRaiseNotificationEvent");
    if (!raise) {
        return;
    }
    WStr text = ToWStrTemp(message);
    WStr id = ToWStrTemp(activity);
    BSTR display = SysAllocStringLen(text.s, len(text));
    BSTR source = SysAllocStringLen(id.s, len(id));
    if (display && source) {
        raise(UiaProviderForRoot(root), NotificationKind_Other, NotificationProcessing_MostRecent, display, source);
    }
    SysFreeString(display);
    SysFreeString(source);
}

// gives the root's controls their elements from `src`, which the root owns
void EnableVirtUia(VirtRoot* root, VirtUiaSource* src) {
    if (!root || root->uia) {
        delete src;
        return;
    }
    InitVirtUia();
    if (!src) {
        src = new VirtUiaSource();
    }
    src->root = root;
    root->uia = src;
}

// PROPID_ACC_NAME from oleacc.h, which only declares it
static const GUID kPropIdAccName = {0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}};

// A native edit's or combo box's UIA element with a name: type, name, value
// and a combo box's drop-down; the window's host provider gives the rest.
// Lives while the control does
struct NativeUiaProvider : IRawElementProviderSimple, IValueProvider, IExpandCollapseProvider {
    AtomicInt refs = 1;
    // null once the control is gone
    HWND hwnd = nullptr;
    bool isCombo = false;
    Str name; // owned

    ~NativeUiaProvider() { str::Free(name); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        static const QITAB qit[] = {QITABENT(NativeUiaProvider, IRawElementProviderSimple),
                                    QITABENT(NativeUiaProvider, IValueProvider),
                                    QITABENT(NativeUiaProvider, IExpandCollapseProvider),
                                    {nullptr}};
        return QISearch(this, qit, id, out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return AtomicIntInc(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        return ComRelease(&refs, [this] { delete this; });
    }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override { return UiaProviderOptions(out); }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID id, IUnknown** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        if (id == UIA_ValuePatternId) {
            *out = static_cast<IValueProvider*>(this);
        } else if (id == UIA_ExpandCollapsePatternId && isCombo) {
            *out = static_cast<IExpandCollapseProvider*>(this);
        }
        if (*out) AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT* out) override {
        if (!out) return E_POINTER;
        VariantInit(out);
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        if (id == UIA_ControlTypePropertyId) {
            out->vt = VT_I4;
            out->lVal = isCombo ? UIA_ComboBoxControlTypeId : UIA_EditControlTypeId;
        } else if (id == UIA_NamePropertyId) {
            return SetBstr(out, name);
        } else if (id == UIA_IsKeyboardFocusablePropertyId) {
            SetBool(out, true);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override {
        return hwnd ? UiaHostProviderFromHwnd(hwnd, out) : UIA_E_ELEMENTNOTAVAILABLE;
    }

    // IValueProvider: a combo box's value is its selection, changed through its list
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR v) override {
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        BOOL readOnly = TRUE;
        get_IsReadOnly(&readOnly);
        if (!IsWindowEnabled(hwnd) || readOnly) return UIA_E_ELEMENTNOTENABLED;
        SetWindowTextW(hwnd, v);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Value(BSTR* out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        int n = GetWindowTextLengthW(hwnd);
        *out = SysAllocStringLen(nullptr, n);
        if (!*out) return E_OUTOFMEMORY;
        GetWindowTextW(hwnd, *out, n + 1);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* out) override {
        if (!out) return E_POINTER;
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        *out = isCombo || (GetWindowLongW(hwnd, GWL_STYLE) & ES_READONLY) != 0;
        return S_OK;
    }

    // IExpandCollapseProvider: a combo box's drop-down list
    HRESULT STDMETHODCALLTYPE Expand() override { return ShowDropDown(TRUE); }
    HRESULT STDMETHODCALLTYPE Collapse() override { return ShowDropDown(FALSE); }
    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState* out) override {
        if (!out) return E_POINTER;
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        bool open = SendMessageW(hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0;
        *out = open ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
        return S_OK;
    }
    HRESULT ShowDropDown(BOOL show) {
        if (!hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        SendMessageW(hwnd, CB_SHOWDROPDOWN, show, 0);
        return S_OK;
    }
};

constexpr UINT_PTR kNativeUiaSubclassId = 0x56554941; // "VUIA"

static LRESULT CALLBACK NativeUiaProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    auto* provider = (NativeUiaProvider*)data;
    if (msg == WM_GETOBJECT && (LONG)lp == UiaRootObjectId) {
        return UiaReturnRawElementProvider(hwnd, wp, lp, provider);
    }
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, NativeUiaProc, kNativeUiaSubclassId);
        UiaReturnRawElementProvider(hwnd, 0, 0, nullptr);
        provider->hwnd = nullptr;
        provider->Release();
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void SetNativeUiaName(HWND hwnd, Str name, bool isCombo) {
    DWORD_PTR data = 0;
    if (GetWindowSubclass(hwnd, NativeUiaProc, kNativeUiaSubclassId, &data)) {
        str::ReplaceWithCopy(&((NativeUiaProvider*)data)->name, name);
        return;
    }
    auto* provider = new NativeUiaProvider();
    provider->hwnd = hwnd;
    provider->isCombo = isCombo;
    provider->name = str::Dup(name);
    SetWindowSubclass(hwnd, NativeUiaProc, kNativeUiaSubclassId, (DWORD_PTR)provider);
}

// Names a control that has no label: an edit's text is its value, not its
// name. UIA gets an edit's or combo box's name from our provider (an editable
// combo box's edit too), MSAA from Dynamic Annotation.
// UIA clients stopped seeing the annotated name in a process with a WebView2;
// that WebView2 is the cause is an inference, not verified.
static void HwndSetUiaNameImpl(HWND hwnd, Str name) {
    if (!hwnd) {
        return;
    }
    Str cls = HwndGetClassName(hwnd);
    bool isCombo = str::EqI(cls, StrL("ComboBox"));
    if (isCombo) {
        COMBOBOXINFO info{.cbSize = sizeof(COMBOBOXINFO)};
        if (GetComboBoxInfo(hwnd, &info) && info.hwndItem && info.hwndItem != hwnd) {
            SetNativeUiaName(info.hwndItem, name, false);
        }
    }
    if (isCombo || str::EqI(cls, StrL("Edit"))) {
        SetNativeUiaName(hwnd, name, isCombo);
    }

    IAccPropServices* props = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(CAccPropServices), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&props));
    if (FAILED(hr) || !props) {
        return;
    }
    props->SetHwndPropStr(hwnd, (DWORD)OBJID_CLIENT, CHILDID_SELF, kPropIdAccName, CWStrTemp(ToWStrTemp(name)));
    props->Release();
}

//--- the root

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::QueryInterface(REFIID id, void** out) {
    static const QITAB qit[] = {QITABENT(VirtUiaRootProvider, IRawElementProviderSimple),
                                QITABENT(VirtUiaRootProvider, IRawElementProviderFragment),
                                QITABENT(VirtUiaRootProvider, IRawElementProviderFragmentRoot),
                                {nullptr}};
    return QISearch(this, qit, id, out);
}

// a top-level window keeps its Window type and title from its host provider
HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::GetPropertyValue(PROPERTYID id, VARIANT* out) {
    if (!out) return E_POINTER;
    VariantInit(out);
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    if (id == UIA_ControlTypePropertyId && IsChildWindow(hwnd)) {
        out->vt = VT_I4;
        out->lVal = UIA_PaneControlTypeId;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::get_HostRawElementProvider(IRawElementProviderSimple** out) {
    return src ? UiaHostProviderFromHwnd(hwnd, out) : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT VirtUiaRootProvider::Node(const Vec<VirtUiaNode>& nodes, int idx, IRawElementProviderFragment** out) {
    *out = nullptr;
    if (idx >= 0 && idx < len(nodes)) {
        *out = new VirtUiaElem(this, nodes[idx]);
    }
    return S_OK;
}

static int FirstChild(const Vec<VirtUiaNode>& nodes, int parent) {
    for (int i = parent + 1; i < len(nodes); i++) {
        if (nodes[i].parent == parent) return i;
    }
    return -1;
}

static int LastChild(const Vec<VirtUiaNode>& nodes, int parent) {
    for (int i = len(nodes) - 1; i > parent; i--) {
        if (nodes[i].parent == parent) return i;
    }
    return -1;
}

static int Sibling(const Vec<VirtUiaNode>& nodes, int idx, int dir) {
    for (int i = idx + dir; i >= 0 && i < len(nodes); i += dir) {
        if (nodes[i].parent == nodes[idx].parent) return i;
    }
    return -1;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::Navigate(NavigateDirection dir, IRawElementProviderFragment** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    Vec<VirtUiaNode> nodes;
    CollectVirtUiaNodes(src, nodes);
    if (dir == NavigateDirection_FirstChild) return Node(nodes, FirstChild(nodes, -1), out);
    if (dir == NavigateDirection_LastChild) return Node(nodes, LastChild(nodes, -1), out);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::get_BoundingRectangle(UiaRect* out) {
    if (!out) return E_POINTER;
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = ScreenRect(hwnd, HwndClientRect(hwnd));
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::SetFocus() {
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    ::SetFocus(hwnd);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::ElementProviderFromPoint(double x, double y,
                                                                        IRawElementProviderFragment** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    Point pt = HwndScreenToClient(hwnd, {(int)x, (int)y});
    Vec<VirtUiaNode> nodes;
    CollectVirtUiaNodes(src, nodes);
    for (int i = len(nodes) - 1; i >= 0; i--) {
        if (nodes[i].rect.Contains(pt)) return Node(nodes, i, out);
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaRootProvider::GetFocus(IRawElementProviderFragment** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!src) return UIA_E_ELEMENTNOTAVAILABLE;
    Vec<VirtUiaNode> nodes;
    CollectVirtUiaNodes(src, nodes);
    for (int i = len(nodes) - 1; i >= 0; i--) {
        if (nodes[i].focused) return Node(nodes, i, out);
    }
    return S_OK;
}

//--- an element

int VirtUiaElem::Find(Vec<VirtUiaNode>& nodes) {
    CollectVirtUiaNodes(root->src, nodes);
    for (int i = 0; i < len(nodes); i++) {
        const VirtUiaNode& n = nodes[i];
        if (n.ctrl == ctrl && n.item == item && n.part == part) return i;
    }
    return -1;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::QueryInterface(REFIID id, void** out) {
    static const QITAB qit[] = {QITABENT(VirtUiaElem, IRawElementProviderSimple),
                                QITABENT(VirtUiaElem, IRawElementProviderFragment),
                                QITABENT(VirtUiaElem, IInvokeProvider),
                                QITABENT(VirtUiaElem, IToggleProvider),
                                QITABENT(VirtUiaElem, IValueProvider),
                                QITABENT(VirtUiaElem, ISelectionItemProvider),
                                {nullptr}};
    return QISearch(this, qit, id, out);
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::GetPatternProvider(PATTERNID id, IUnknown** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    VirtUiaRole role = nodes[idx].role;
    if (id == UIA_InvokePatternId && role == VirtUiaRole::Button) {
        *out = static_cast<IInvokeProvider*>(this);
    } else if (id == UIA_TogglePatternId && role == VirtUiaRole::Toggle) {
        *out = static_cast<IToggleProvider*>(this);
    } else if (id == UIA_ValuePatternId && (role == VirtUiaRole::ComboBox || role == VirtUiaRole::Edit)) {
        *out = static_cast<IValueProvider*>(this);
    } else if (id == UIA_SelectionItemPatternId && (role == VirtUiaRole::ListItem || role == VirtUiaRole::TabItem)) {
        *out = static_cast<ISelectionItemProvider*>(this);
    }
    if (*out) AddRef();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::GetPropertyValue(PROPERTYID id, VARIANT* out) {
    if (!out) return E_POINTER;
    VariantInit(out);
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    const VirtUiaNode& n = nodes[idx];
    switch (id) {
        case UIA_ControlTypePropertyId:
            out->vt = VT_I4;
            out->lVal = ControlTypeOf(n.role);
            break;
        case UIA_NamePropertyId:
            return SetBstr(out, n.name);
        case UIA_ItemStatusPropertyId:
            if (n.status) return SetBstr(out, n.status);
            break;
        case UIA_ValueValuePropertyId:
            if (n.role == VirtUiaRole::ComboBox || n.role == VirtUiaRole::Edit) return SetBstr(out, n.value);
            break;
        case UIA_ToggleToggleStatePropertyId:
            if (n.role == VirtUiaRole::Toggle) {
                out->vt = VT_I4;
                out->lVal = n.on ? ToggleState_On : ToggleState_Off;
            }
            break;
        case UIA_SelectionItemIsSelectedPropertyId:
            if (n.role == VirtUiaRole::ListItem || n.role == VirtUiaRole::TabItem) SetBool(out, n.on);
            break;
        case UIA_IsEnabledPropertyId:
            SetBool(out, n.enabled);
            break;
        case UIA_HasKeyboardFocusPropertyId:
            SetBool(out, n.focused);
            break;
        case UIA_IsKeyboardFocusablePropertyId:
            SetBool(out, n.role != VirtUiaRole::Text);
            break;
        case UIA_IsOffscreenPropertyId:
            SetBool(out, n.rect.IsEmpty());
            break;
        case UIA_IsControlElementPropertyId:
        case UIA_IsContentElementPropertyId:
            SetBool(out, true);
            break;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::Navigate(NavigateDirection dir, IRawElementProviderFragment** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    switch (dir) {
        case NavigateDirection_Parent:
            if (nodes[idx].parent >= 0) return root->Node(nodes, nodes[idx].parent, out);
            *out = root;
            root->AddRef();
            return S_OK;
        case NavigateDirection_FirstChild:
            return root->Node(nodes, FirstChild(nodes, idx), out);
        case NavigateDirection_LastChild:
            return root->Node(nodes, LastChild(nodes, idx), out);
        case NavigateDirection_NextSibling:
            return root->Node(nodes, Sibling(nodes, idx, 1), out);
        case NavigateDirection_PreviousSibling:
            return root->Node(nodes, Sibling(nodes, idx, -1), out);
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::GetRuntimeId(SAFEARRAY** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    Vec<VirtUiaNode> nodes;
    if (Find(nodes) < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    LONG values[] = {UiaAppendRuntimeId, (LONG)(INT_PTR)ctrl, item, part};
    SAFEARRAY* id = SafeArrayCreateVector(VT_I4, 0, dimof(values));
    if (!id) return E_OUTOFMEMORY;
    for (LONG i = 0; i < (LONG)dimof(values); i++) {
        SafeArrayPutElement(id, &i, &values[i]);
    }
    *out = id;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_BoundingRectangle(UiaRect* out) {
    if (!out) return E_POINTER;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = ScreenRect(root->hwnd, nodes[idx].rect);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::SetFocus() {
    Vec<VirtUiaNode> nodes;
    if (Find(nodes) < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    ::SetFocus(root->hwnd);
    if (ctrl->HasFlag(vwfFocusable)) {
        root->src->root->SetFocus(ctrl);
    }
    return S_OK;
}

HRESULT VirtUiaElem::Activate() {
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!nodes[idx].enabled) return UIA_E_ELEMENTNOTENABLED;
    root->src->Activate(nodes[idx]);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_ToggleState(ToggleState* out) {
    if (!out) return E_POINTER;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = nodes[idx].on ? ToggleState_On : ToggleState_Off;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_Value(BSTR* out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    WStr ws = ToWStrTemp(nodes[idx].value);
    *out = SysAllocStringLen(ws.s, len(ws));
    return *out ? S_OK : E_OUTOFMEMORY;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_IsReadOnly(BOOL* out) {
    if (!out) return E_POINTER;
    *out = TRUE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_IsSelected(BOOL* out) {
    if (!out) return E_POINTER;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = nodes[idx].on;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE VirtUiaElem::get_SelectionContainer(IRawElementProviderSimple** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    Vec<VirtUiaNode> nodes;
    int idx = Find(nodes);
    if (idx < 0) return UIA_E_ELEMENTNOTAVAILABLE;
    int parent = nodes[idx].parent;
    if (parent < 0) return S_OK;
    *out = new VirtUiaElem(root, nodes[parent]);
    return S_OK;
}
