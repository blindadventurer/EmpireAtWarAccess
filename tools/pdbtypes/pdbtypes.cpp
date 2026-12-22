// pdbtypes: dumps class layouts and function signatures from a PDB with Microsoft DIA.
//   pdbtypes <pdb> class <Name>      fields (offset, size, type) and base classes, vtable funcs
//   pdbtypes <pdb> func <regex>      functions whose name matches (RVA, signature)
//   pdbtypes <pdb> data <regex>      global data whose name matches (RVA, type)
// Loads msdia140.dll by path (no registration): DIA SDK of Visual Studio Build Tools.
#include <windows.h>
#include <atlbase.h>
#include <cstdio>
#include <regex>
#include <string>
#include "dia2.h"
#include "diacreate.h"

#pragma comment(lib, "diaguids.lib")

static std::wstring TypeName(IDiaSymbol* t);

static std::wstring Str(BSTR b) {
    std::wstring s = b ? b : L"";
    if (b) SysFreeString(b);
    return s;
}

static std::wstring TypeName(IDiaSymbol* t) {
    if (!t) return L"?";
    DWORD tag = 0;
    t->get_symTag(&tag);
    BSTR b = nullptr;
    CComPtr<IDiaSymbol> inner;
    ULONGLONG len = 0;
    switch (tag) {
    case SymTagBaseType: {
        DWORD bt = 0;
        t->get_baseType(&bt);
        t->get_length(&len);
        const wchar_t* n = L"base";
        switch (bt) {
        case btVoid: n = L"void"; break;
        case btChar: n = L"char"; break;
        case btWChar: n = L"wchar_t"; break;
        case btInt: n = len == 1 ? L"int8" : len == 2 ? L"int16" : len == 8 ? L"int64" : L"int"; break;
        case btUInt: n = len == 1 ? L"uint8" : len == 2 ? L"uint16" : len == 8 ? L"uint64" : L"uint"; break;
        case btFloat: n = len == 4 ? L"float" : L"double"; break;
        case btBool: n = L"bool"; break;
        case btLong: n = L"long"; break;
        case btULong: n = L"ulong"; break;
        }
        return n;
    }
    case SymTagPointerType:
        t->get_type(&inner);
        return TypeName(inner) + L"*";
    case SymTagArrayType: {
        t->get_type(&inner);
        DWORD cnt = 0;
        t->get_count(&cnt);
        return TypeName(inner) + L"[" + std::to_wstring(cnt) + L"]";
    }
    case SymTagFunctionType:
        return L"fn";
    default:
        if (t->get_name(&b) == S_OK) return Str(b);
        return L"tag" + std::to_wstring(tag);
    }
}

static void DumpClass(IDiaSymbol* global, const wchar_t* name) {
    CComPtr<IDiaEnumSymbols> en;
    if (global->findChildren(SymTagUDT, name, nsCaseSensitive, &en) != S_OK) return;
    CComPtr<IDiaSymbol> udt;
    ULONG got = 0;
    // The first definition with a size (forward declarations have 0).
    while (en->Next(1, &udt, &got) == S_OK && got == 1) {
        ULONGLONG len = 0;
        udt->get_length(&len);
        if (len) break;
        udt.Release();
    }
    if (!udt) {
        wprintf(L"no class %s\n", name);
        return;
    }
    ULONGLONG len = 0;
    udt->get_length(&len);
    wprintf(L"class %s size 0x%llX\n", name, len);
    CComPtr<IDiaEnumSymbols> kids;
    udt->findChildren(SymTagNull, nullptr, nsNone, &kids);
    CComPtr<IDiaSymbol> k;
    while (kids->Next(1, &k, &got) == S_OK && got == 1) {
        DWORD tag = 0;
        k->get_symTag(&tag);
        BSTR b = nullptr;
        k->get_name(&b);
        std::wstring n = Str(b);
        CComPtr<IDiaSymbol> type;
        k->get_type(&type);
        if (tag == SymTagData) {
            LONG off = 0;
            DWORD loc = 0;
            k->get_locationType(&loc);
            ULONGLONG tl = 0;
            if (type) type->get_length(&tl);
            if (loc == LocIsThisRel) {
                k->get_offset(&off);
                wprintf(L"  +0x%03lX  %-40s %s (0x%llX)\n", off, n.c_str(), TypeName(type).c_str(), tl);
            } else if (loc == LocIsBitField) {
                k->get_offset(&off);
                DWORD pos = 0;
                ULONGLONG bl = 0;
                k->get_bitPosition(&pos);
                k->get_length(&bl);
                wprintf(L"  +0x%03lX  %-40s bit %lu:%llu\n", off, n.c_str(), pos, bl);
            } else {
                wprintf(L"  static   %-40s %s\n", n.c_str(), TypeName(type).c_str());
            }
        } else if (tag == SymTagBaseClass) {
            LONG off = 0;
            k->get_offset(&off);
            wprintf(L"  base +0x%03lX %s\n", off, n.c_str());
        } else if (tag == SymTagFunction) {
            BOOL virt = FALSE;
            k->get_virtual(&virt);
            DWORD vo = 0;
            if (virt) k->get_virtualBaseOffset(&vo);
            DWORD rva = 0;
            k->get_relativeVirtualAddress(&rva);
            if (virt) wprintf(L"  vfunc [0x%03lX] %s  rva %07lX\n", vo, n.c_str(), rva);
        }
        k.Release();
    }
}

static void DumpFuncs(IDiaSymbol* global, const std::wregex& re, enum SymTagEnum tag) {
    CComPtr<IDiaEnumSymbols> en;
    if (global->findChildren(tag, nullptr, nsNone, &en) != S_OK) return;
    CComPtr<IDiaSymbol> s;
    ULONG got = 0;
    int shown = 0;
    while (en->Next(1, &s, &got) == S_OK && got == 1) {
        BSTR b = nullptr;
        s->get_name(&b);
        std::wstring n = Str(b);
        if (std::regex_search(n, re)) {
            DWORD rva = 0;
            s->get_relativeVirtualAddress(&rva);
            BSTR u = nullptr;
            std::wstring sig;
            if (s->get_undecoratedNameEx(0, &u) == S_OK) sig = Str(u);
            CComPtr<IDiaSymbol> type;
            s->get_type(&type);
            ULONGLONG len = 0;
            s->get_length(&len);
            wprintf(L"%07lX len %5llu  %s  |  %s\n", rva, len, n.c_str(),
                    tag == SymTagData ? TypeName(type).c_str() : sig.c_str());
            if (++shown >= 400) break;
        }
        s.Release();
    }
}

static void DumpEnum(IDiaSymbol* global, const wchar_t* name) {
    CComPtr<IDiaEnumSymbols> en;
    if (global->findChildren(SymTagEnum, name, nsCaseSensitive, &en) != S_OK) return;
    CComPtr<IDiaSymbol> e;
    ULONG got = 0;
    if (en->Next(1, &e, &got) != S_OK || got != 1) {
        wprintf(L"no enum %s\n", name);
        return;
    }
    wprintf(L"enum %s\n", name);
    CComPtr<IDiaEnumSymbols> kids;
    e->findChildren(SymTagData, nullptr, nsNone, &kids);
    CComPtr<IDiaSymbol> k;
    while (kids->Next(1, &k, &got) == S_OK && got == 1) {
        BSTR b = nullptr;
        k->get_name(&b);
        VARIANT v;
        VariantInit(&v);
        k->get_value(&v);
        VariantChangeType(&v, &v, 0, VT_I8);
        wprintf(L"  %lld %s\n", v.llVal, Str(b).c_str());
        k.Release();
    }
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) {
        wprintf(L"usage: pdbtypes <pdb> class|func|data <name or regex>\n");
        return 1;
    }
    CoInitialize(nullptr);
    CComPtr<IDiaDataSource> src;
    HRESULT hr = NoRegCoCreate(L"msdia140.dll", __uuidof(DiaSource), __uuidof(IDiaDataSource), (void**)&src);
    if (FAILED(hr)) {
        wprintf(L"cannot create DIA (msdia140.dll next to the exe?) %08lX\n", hr);
        return 2;
    }
    if (FAILED(src->loadDataFromPdb(argv[1]))) {
        wprintf(L"cannot open %s\n", argv[1]);
        return 3;
    }
    CComPtr<IDiaSession> session;
    src->openSession(&session);
    CComPtr<IDiaSymbol> global;
    session->get_globalScope(&global);
    std::wstring mode = argv[2];
    for (int i = 3; i < argc; ++i) {
        if (mode == L"class")
            DumpClass(global, argv[i]);
        else if (mode == L"func")
            DumpFuncs(global, std::wregex(argv[i]), SymTagFunction);
        else if (mode == L"enum")
            DumpEnum(global, argv[i]);
        else if (mode == L"data")
            DumpFuncs(global, std::wregex(argv[i]), SymTagData);
    }
    return 0;
}
