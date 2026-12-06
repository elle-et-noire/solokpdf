// Prints the UI Automation elements under a window as a native client
// (Narrator, NVDA) sees them, one per line: control type id, tab, name.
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
    // a name may hold a newline; the line format can't
    for (UINT i = 0; name && i < SysStringLen(name); i++) {
        if (name[i] == L'\n' || name[i] == L'\r' || name[i] == L'\t') name[i] = L' ';
    }
    wprintf(L"%d\t%ls\t%d\n", (int)type, name ? name : L"", offscreen ? 1 : 0);
    SysFreeString(name);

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

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* uia = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation),
                                  (void**)&uia);
    if (FAILED(hr) || !uia) {
        fprintf(stderr, "UI Automation unavailable\n");
        return 1;
    }
    IUIAutomationElement* root = nullptr;
    hr = uia->ElementFromHandle((HWND)(intptr_t)_atoi64(argv[1]), &root);
    if (FAILED(hr) || !root) {
        fprintf(stderr, "no element for the window\n");
        return 1;
    }
    IUIAutomationTreeWalker* walker = nullptr;
    uia->get_ControlViewWalker(&walker);
    _setmode(_fileno(stdout), _O_U8TEXT);
    Walk(walker, root, 0);
    walker->Release();
    root->Release();
    uia->Release();
    CoUninitialize();
    return 0;
}
