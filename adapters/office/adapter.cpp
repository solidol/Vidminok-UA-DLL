#include <atlbase.h>
#include <atlcom.h>

#include "declension_h.h"
#include <g_case/api.h>

#include <string>
#include <vector>

namespace {

constexpr GUID typeLibraryId{
    0x43d74ff4, 0x3b90, 0x4007, {0xb7, 0x35, 0xc3, 0xac, 0xaa, 0x52, 0x63, 0x13}};

class OfficeModule : public ATL::CAtlDllModuleT<OfficeModule> {
public:
    DECLARE_LIBID(typeLibraryId)
};

OfficeModule officeModule;

std::wstring sibling(const wchar_t *filename) {
    std::wstring path(32768, L'\0');
    const auto length = GetModuleFileNameW(ATL::_AtlBaseModule.GetModuleInstance(),
        path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size()) AtlThrow(HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
    path.resize(length);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += filename;
    return path;
}

// Only load the core next to the adapter. Keep it alive for the COM object
// so all calls share the native module and its dictionary state.
// Завантажуємо ядро поруч з адаптером. Тримаємо його завантаженим, доки
// живе COM-об’єкт, щоб виклики використовували спільний стан словника.
class CoreModule {
public:
    ~CoreModule() { if (module_) FreeLibrary(module_); }

    template<class Function>
    Function get(const char *name) {
        if (!module_) {
            const auto path = sibling(L"g_case.dll");
            module_ = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!module_) AtlThrow(HRESULT_FROM_WIN32(GetLastError()));
        }
        const auto symbol = GetProcAddress(module_, name);
        if (!symbol) AtlThrow(HRESULT_FROM_WIN32(GetLastError()));
        Function function;
        static_assert(sizeof(function) == sizeof(symbol));
        CopyMemory(&function, &symbol, sizeof(function));
        return function;
    }

private:
    HMODULE module_ = nullptr;
};

std::wstring text(BSTR value) {
    const auto length = SysStringLen(value);
    if (!length) return {};
    std::wstring result(value, length);
    if (result.find(L'\0') != result.npos) AtlThrow(E_INVALIDARG);
    return result;
}

std::vector<GCaseCodeUnit> units(const std::wstring &value) {
    std::vector<GCaseCodeUnit> result(value.begin(), value.end());
    result.push_back(0);
    return result;
}

int32_t sexCode(BSTR value) {
    const auto label = text(value);
    if (label.empty()) return G_CASE_SEX_AUTO;
    if (label == L"м" || label == L"М") return G_CASE_SEX_MALE;
    if (label == L"ж" || label == L"Ж") return G_CASE_SEX_FEMALE;
    AtlThrow(E_INVALIDARG);
}

void checkStatus(GCaseStatus status) {
    if (status == G_CASE_OK) return;
    switch (status) {
    case G_CASE_INVALID_ARGUMENT:
    case G_CASE_INVALID_UTF16:
    case G_CASE_SEX_UNDETERMINED: AtlThrow(E_INVALIDARG);
    case G_CASE_UNSUPPORTED_NAME: AtlThrow(E_NOTIMPL);
    default: AtlThrow(E_FAIL);
    }
}

template<class Call>
std::wstring fetch(const std::wstring &input, Call &&call) {
    const auto encoded = units(input);
    uint32_t count = 0;
    checkStatus(call(encoded.data(), static_cast<GCaseCodeUnit *>(nullptr), 0, &count));
    for (;;) {
        if (!count) AtlThrow(E_UNEXPECTED);
        std::vector<GCaseCodeUnit> output(count);
        const auto status = call(encoded.data(), output.data(), count, &count);
        if (status == G_CASE_BUFFER_TOO_SMALL) continue;
        checkStatus(status);
        if (!count || count > output.size()) AtlThrow(E_UNEXPECTED);
        return {output.begin(), output.begin() + (count - 1)};
    }
}

BSTR allocate(const std::wstring &value) {
    if (value.size() > UINT_MAX) AtlThrow(E_OUTOFMEMORY);
    const auto result = SysAllocStringLen(value.data(), static_cast<UINT>(value.size()));
    if (!result) AtlThrow(E_OUTOFMEMORY);
    return result;
}

template<class Body>
HRESULT checked(Body &&body) noexcept {
    try {
        body();
        return S_OK;
    } catch (const ATL::CAtlException &error) {
        return error.m_hr;
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}

template<class Body>
HRESULT writeResult(BSTR *result, Body &&body) noexcept {
    if (!result) return E_POINTER;
    *result = nullptr;
    return checked([&] { *result = allocate(body()); });
}

std::wstring join(const std::wstring &left, const std::wstring &right) {
    if (left.empty()) return right;
    if (right.empty()) return left;
    return left + L" " + right;
}

class ATL_NO_VTABLE OfficeDeclension :
    public ATL::CComObjectRootEx<ATL::CComSingleThreadModel>,
    public ATL::CComCoClass<OfficeDeclension, &__uuidof(Declension)>,
    public ATL::IDispatchImpl<IDeclension, &__uuidof(IDeclension), &typeLibraryId, 0xffff, 0xffff> {
public:
    DECLARE_REGISTRY_RESOURCEID(101)
    DECLARE_NOT_AGGREGATABLE(OfficeDeclension)

    BEGIN_COM_MAP(OfficeDeclension)
        COM_INTERFACE_ENTRY(IDeclension)
        COM_INTERFACE_ENTRY(IDispatch)
    END_COM_MAP()

    STDMETHOD(GetFIOPadeg)(BSTR surname, BSTR given, BSTR patronymic,
        BSTR sex, LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] { return decline("GCaseDeclineFullNameW",
            join(join(text(surname), text(given)), text(patronymic)), sexCode(sex), grammaticalCase); });
    }

    STDMETHOD(GetFIOPadegFS)(BSTR name, BSTR sex, LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] { return decline("GCaseDeclineFullNameW",
            text(name), sexCode(sex), grammaticalCase); });
    }

    STDMETHOD(GetIFPadeg)(BSTR given, BSTR surname, BSTR sex, LONG grammaticalCase,
        BSTR *result) override {
        return writeResult(result, [&] { return decline("GCaseDeclineFullNameW",
            join(text(surname), text(given)), sexCode(sex), grammaticalCase); });
    }

    STDMETHOD(GetIFPadegFS)(BSTR name, BSTR sex, LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] {
            const auto input = text(name);
            // The historical COM methods take given name first and return surname first.
            // Історичні COM-методи приймають спочатку ім’я, а повертають спочатку прізвище.
            const auto given = part(input, G_CASE_FULL_NAME_SURNAME);
            const auto surname = part(input, G_CASE_FULL_NAME_GIVEN_NAME);
            const auto patronymic = part(input, G_CASE_FULL_NAME_PATRONYMIC);
            return decline("GCaseDeclineFullNameW", join(join(surname, given), patronymic),
                sexCode(sex), grammaticalCase);
        });
    }

    STDMETHOD(GetAppointmentPadeg)(BSTR position, LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] { return decline("GCaseDeclineOrganizationW",
            text(position), G_CASE_ORGANIZATION_POSITION, grammaticalCase); });
    }

    STDMETHOD(GetOfficePadeg)(BSTR division, LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] { return decline("GCaseDeclineOrganizationW",
            text(division), G_CASE_ORGANIZATION_UNIT, grammaticalCase); });
    }

    STDMETHOD(GetSex)(BSTR patronymic, LONG *result) override {
        if (!result) return E_POINTER;
        *result = -1;
        return checked([&] {
            const auto input = units(text(patronymic));
            int32_t sex;
            const auto status = core_.get<decltype(&GCaseInferPatronymicSexW)>(
                "GCaseInferPatronymicSexW")(input.data(), &sex);
            if (status == G_CASE_SEX_UNDETERMINED || input.front() == 0) return;
            checkStatus(status);
            *result = sex == G_CASE_SEX_MALE ? 1 : 0;
        });
    }

    STDMETHOD(SeparateFIO)(BSTR name, BSTR *surname, BSTR *given, BSTR *patronymic) override {
        if (!surname || !given || !patronymic) return E_POINTER;
        if (surname == given || surname == patronymic || given == patronymic) return E_INVALIDARG;
        return checked([&] {
            const auto input = text(name);
            // Retain all caller values until every replacement has been allocated.
            // Зберігаємо значення клієнта до виділення пам’яті для всіх трьох результатів.
            ATL::CComBSTR last, first, middle;
            last.Attach(allocate(part(input, G_CASE_FULL_NAME_SURNAME)));
            first.Attach(allocate(part(input, G_CASE_FULL_NAME_GIVEN_NAME)));
            middle.Attach(allocate(part(input, G_CASE_FULL_NAME_PATRONYMIC)));
            SysFreeString(*surname);
            SysFreeString(*given);
            SysFreeString(*patronymic);
            *surname = last.Detach();
            *given = first.Detach();
            *patronymic = middle.Detach();
        });
    }

    STDMETHOD(GetFullAppointmentPadeg)(BSTR position, BSTR division,
        LONG grammaticalCase, BSTR *result) override {
        return writeResult(result, [&] {
            const auto title = text(position);
            const auto unit = text(division);
            if (title.empty()) return decline("GCaseDeclineOrganizationW", unit,
                G_CASE_ORGANIZATION_UNIT, grammaticalCase);
            const auto dependent = unit.empty() ? unit : decline("GCaseDeclineOrganizationW",
                unit, G_CASE_ORGANIZATION_UNIT, G_CASE_GENITIVE);
            return decline("GCaseDeclineOrganizationW", join(title, dependent),
                G_CASE_ORGANIZATION_POSITION, grammaticalCase);
        });
    }

    STDMETHOD(UpdateDictionary)(VARIANT_BOOL *result) override {
        if (!result) return E_POINTER;
        *result = VARIANT_FALSE;
        return checked([&] {
            const auto path = units(dictionaryFile_);
            const auto reload = core_.get<decltype(&GCaseReloadExceptionsW)>("GCaseReloadExceptionsW");
            if (reload(dictionaryFile_.empty() ? nullptr : path.data()) == G_CASE_OK) {
                *result = VARIANT_TRUE;
            }
        });
    }

    STDMETHOD(get_DictionaryFileName)(BSTR *result) override {
        return writeResult(result, [&] {
            return dictionaryFile_.empty() ? sibling(L"data\\exceptions.txt") : dictionaryFile_;
        });
    }

    STDMETHOD(put_DictionaryFileName)(BSTR path) override {
        return checked([&] { dictionaryFile_ = text(path); });
    }

private:
    std::wstring decline(const char *name, const std::wstring &input, int32_t mode, LONG grammaticalCase) {
        const auto function = core_.get<decltype(&GCaseDeclineGivenNameW)>(name);
        return fetch(input, [&](const auto *source, auto *output, auto capacity, auto *required) {
            return function(source, mode, grammaticalCase, output, capacity, required);
        });
    }

    std::wstring part(const std::wstring &input, int32_t index) {
        const auto function = core_.get<decltype(&GCaseGetFullNamePartW)>("GCaseGetFullNamePartW");
        return fetch(input, [&](const auto *source, auto *output, auto capacity, auto *required) {
            return function(source, index, output, capacity, required);
        });
    }

    CoreModule core_;
    std::wstring dictionaryFile_;
};

}

OBJECT_ENTRY_AUTO(__uuidof(Declension), OfficeDeclension)

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID reserved) {
    return officeModule.DllMain(reason, reserved);
}

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **result) {
    return officeModule.DllGetClassObject(clsid, iid, result);
}

extern "C" HRESULT WINAPI DllCanUnloadNow() {
    return officeModule.DllCanUnloadNow();
}

extern "C" HRESULT WINAPI DllRegisterServer() {
    return officeModule.DllRegisterServer();
}

extern "C" HRESULT WINAPI DllUnregisterServer() {
    return officeModule.DllUnregisterServer();
}

// regsvr32 /n /i:user selects ATL's current-user class and type-library registration.
// regsvr32 /n /i:user реєструє клас і бібліотеку типів ATL для поточного користувача.
extern "C" HRESULT WINAPI DllInstall(BOOL install, LPCWSTR argument) {
    if (!argument || CompareStringOrdinal(argument, -1, L"user", -1, TRUE) != CSTR_EQUAL) {
        return E_INVALIDARG;
    }
    const auto status = ATL::AtlSetPerUserRegistration(true);
    if (FAILED(status)) return status;
    const auto result = install ? DllRegisterServer() : DllUnregisterServer();
    ATL::AtlSetPerUserRegistration(false);
    return result;
}
