// Prints the UI Automation elements under a window as a native client
// (Narrator, NVDA) sees them, with type, name, visibility and item status.
// Built and run by uia-names.ts.
#include <windows.h>
#include <uiautomation.h>
#include <stdio.h>
#include <io.h>
#include <fcntl.h>

static void Walk(IUIAutomationTreeWalker* walker, IUIAutomationElement* el, int depth) {
    if (depth > 40) {
        return;
    }
    CONTROLTYPEID type = 0;
    el->get_CurrentControlType(&type);
    BSTR name = nullptr;
    el->get_CurrentName(&name);
    BOOL offscreen = FALSE;
    el->get_CurrentIsOffscreen(&offscreen);
    BSTR status = nullptr;
    el->get_CurrentItemStatus(&status);
    // a name may hold a newline; the line format can't
    for (UINT i = 0; name && i < SysStringLen(name); i++) {
        if (name[i] == L'\n' || name[i] == L'\r' || name[i] == L'\t') name[i] = L' ';
    }
    wprintf(L"%d\t%ls\t%d\t%ls\n", (int)type, name ? name : L"", offscreen ? 1 : 0, status ? status : L"");
    SysFreeString(name);
    SysFreeString(status);

    IUIAutomationElement* child = nullptr;
    walker->GetFirstChildElement(el, &child);
    while (child) {
        Walk(walker, child, depth + 1);
        IUIAutomationElement* next = nullptr;
        walker->GetNextSiblingElement(child, &next);
        child->Release();
        child = next;
    }
}

static HRESULT InvokeNamed(IUIAutomation* uia, IUIAutomationElement* root, const WCHAR* name) {
    VARIANT value{};
    value.vt = VT_BSTR;
    value.bstrVal = SysAllocString(name);
    IUIAutomationCondition* condition = nullptr;
    HRESULT hr = uia->CreatePropertyCondition(UIA_NamePropertyId, value, &condition);
    VariantClear(&value);
    if (FAILED(hr)) return hr;
    IUIAutomationElement* element = nullptr;
    hr = root->FindFirst(TreeScope_Descendants, condition, &element);
    condition->Release();
    if (FAILED(hr) || !element) return E_FAIL;
    IUIAutomationInvokePattern* invoke = nullptr;
    hr = element->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&invoke));
    element->Release();
    if (FAILED(hr)) return hr;
    hr = invoke->Invoke();
    invoke->Release();
    return hr;
}

struct PageNotification : IUIAutomationNotificationEventHandler {
    LONG refs = 1;
    HANDLE received = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    ~PageNotification() { CloseHandle(received); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IUIAutomationNotificationEventHandler)) {
            *out = this;
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG count = InterlockedDecrement(&refs);
        if (!count) delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE HandleNotificationEvent(IUIAutomationElement*, NotificationKind, NotificationProcessing,
                                                      BSTR message, BSTR activity) override {
        if (activity && message && wcscmp(activity, L"Page") == 0 && wcscmp(message, L"Page 2") == 0) {
            SetEvent(received);
        }
        return S_OK;
    }
};

static HRESULT ObservePageChange(IUIAutomation* uia, IUIAutomationElement* root) {
    IUIAutomation5* events = nullptr;
    HRESULT hr = uia->QueryInterface(IID_PPV_ARGS(&events));
    if (FAILED(hr)) return hr;
    auto* handler = new PageNotification();
    hr = events->AddNotificationEventHandler(root, TreeScope_Subtree, nullptr, handler);
    if (SUCCEEDED(hr)) {
        puts("READY");
        fflush(stdout);
        if (WaitForSingleObject(handler->received, 8000) != WAIT_OBJECT_0) hr = E_FAIL;
        events->RemoveNotificationEventHandler(root, handler);
    }
    handler->Release();
    events->Release();
    return hr;
}

struct ReaderEvents : IUIAutomationEventHandler,
                      IUIAutomationFocusChangedEventHandler,
                      IUIAutomationPropertyChangedEventHandler {
    LONG refs = 1;
    HANDLE selection = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE focus = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE toggle = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    ~ReaderEvents() {
        CloseHandle(selection);
        CloseHandle(focus);
        CloseHandle(toggle);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IUIAutomationEventHandler)) {
            *out = static_cast<IUIAutomationEventHandler*>(this);
        } else if (iid == __uuidof(IUIAutomationFocusChangedEventHandler)) {
            *out = static_cast<IUIAutomationFocusChangedEventHandler*>(this);
        } else if (iid == __uuidof(IUIAutomationPropertyChangedEventHandler)) {
            *out = static_cast<IUIAutomationPropertyChangedEventHandler*>(this);
        } else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG count = InterlockedDecrement(&refs);
        if (!count) delete this;
        return count;
    }

    static bool Named(IUIAutomationElement* sender, const wchar_t* expected) {
        BSTR name = nullptr;
        sender->get_CurrentName(&name);
        bool matches = name && wcsstr(name, expected) == name;
        SysFreeString(name);
        return matches;
    }

    HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement* sender, EVENTID id) override {
        if (id == UIA_SelectionItem_ElementSelectedEventId && Named(sender, L"Square, Page 1")) SetEvent(selection);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE HandleFocusChangedEvent(IUIAutomationElement* sender) override {
        if (Named(sender, L"Square, Page 1")) SetEvent(focus);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE HandlePropertyChangedEvent(IUIAutomationElement* sender, PROPERTYID id,
                                                         VARIANT value) override {
        if (id == UIA_ToggleToggleStatePropertyId && value.vt == VT_I4 && value.lVal == ToggleState_On &&
            Named(sender, L"Match Case")) {
            SetEvent(toggle);
        }
        return S_OK;
    }
};

static HRESULT ObserveReaderChange(IUIAutomation* uia, IUIAutomationElement* root, bool annotation) {
    auto* handler = new ReaderEvents();
    HRESULT hr;
    if (annotation) {
        hr = uia->AddAutomationEventHandler(UIA_SelectionItem_ElementSelectedEventId, root, TreeScope_Subtree, nullptr,
                                            handler);
        if (SUCCEEDED(hr)) hr = uia->AddFocusChangedEventHandler(nullptr, handler);
    } else {
        PROPERTYID id = UIA_ToggleToggleStatePropertyId;
        hr = uia->AddPropertyChangedEventHandlerNativeArray(root, TreeScope_Subtree, nullptr, handler, &id, 1);
    }
    if (SUCCEEDED(hr)) {
        puts("READY");
        fflush(stdout);
        HANDLE handles[] = {handler->selection, handler->focus};
        DWORD result =
            annotation ? WaitForMultipleObjects(2, handles, TRUE, 8000) : WaitForSingleObject(handler->toggle, 8000);
        if (result != WAIT_OBJECT_0) {
            fprintf(stderr, "UIA event timeout (selection=%d focus=%d toggle=%d)\n",
                    WaitForSingleObject(handler->selection, 0) == WAIT_OBJECT_0,
                    WaitForSingleObject(handler->focus, 0) == WAIT_OBJECT_0,
                    WaitForSingleObject(handler->toggle, 0) == WAIT_OBJECT_0);
            hr = E_FAIL;
        }
    }
    uia->RemoveAllEventHandlers();
    handler->Release();
    return hr;
}

int wmain(int argc, WCHAR** argv) {
    if (argc < 2 || argc > 3) {
        return 2;
    }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool observePage = argc == 3 && wcscmp(argv[2], L"--observe-page") == 0;
    bool observeAnnotation = argc == 3 && wcscmp(argv[2], L"--observe-annotation") == 0;
    bool observeToggle = argc == 3 && wcscmp(argv[2], L"--observe-toggle") == 0;
    IUIAutomation* uia = nullptr;
    const CLSID& clsid =
        observePage || observeAnnotation || observeToggle ? __uuidof(CUIAutomation8) : __uuidof(CUIAutomation);
    HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia));
    if (FAILED(hr) || !uia) {
        fprintf(stderr, "UI Automation unavailable\n");
        return 1;
    }
    IUIAutomationElement* root = nullptr;
    hr = uia->ElementFromHandle((HWND)(intptr_t)_wtoi64(argv[1]), &root);
    if (FAILED(hr) || !root) {
        fprintf(stderr, "no element for the window\n");
        return 1;
    }
    if (observePage) {
        hr = ObservePageChange(uia, root);
    } else if (observeAnnotation || observeToggle) {
        hr = ObserveReaderChange(uia, root, observeAnnotation);
    } else if (argc == 3) {
        hr = InvokeNamed(uia, root, argv[2]);
    } else {
        IUIAutomationTreeWalker* walker = nullptr;
        uia->get_ControlViewWalker(&walker);
        _setmode(_fileno(stdout), _O_U8TEXT);
        Walk(walker, root, 0);
        walker->Release();
    }
    root->Release();
    uia->Release();
    CoUninitialize();
    if (FAILED(hr)) fprintf(stderr, "UI Automation request failed: 0x%08lx\n", (unsigned long)hr);
    return FAILED(hr) ? 1 : 0;
}
