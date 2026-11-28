#include <g_case/api.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <oleauto.h>

#include <atomic>
#include <new>

namespace {

// The probe has its own CLSID and exposes only late-bound ABI version lookup.
// Прототип має власний CLSID і надає лише пізнє зв’язування для запиту версії ABI.
constexpr CLSID probeClass = {
    0x7a8b101a, 0xadee, 0x4f5c, {0xbf, 0xd0, 0xd0, 0x44, 0x30, 0x5b, 0x58, 0xc4}};
constexpr DISPID abiVersionId = 1;

std::atomic<long> liveObjects{0};
std::atomic<long> serverLocks{0};

// Count both factories and dispatch objects while clients hold references.
// Облік охоплює фабрики й об’єкти диспетчеризації, поки клієнти тримають посилання.
template<class Interface>
class Counted : public Interface {
public:
    Counted() { ++liveObjects; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG remaining = --references_;
        if (remaining == 0) {
            delete this;
        }
        return remaining;
    }

protected:
    virtual ~Counted() { --liveObjects; }

private:
    std::atomic<ULONG> references_{1};
};

class Probe final : public Counted<IDispatch> {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_IDispatch) return E_NOINTERFACE;
        *result = static_cast<IDispatch *>(this);
        AddRef();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT *count) override {
        if (!count) return E_POINTER;
        *count = 0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo **info) override {
        if (!info) return E_POINTER;
        *info = nullptr;
        return DISP_E_BADINDEX;
    }

    HRESULT STDMETHODCALLTYPE GetIDsOfNames(
        REFIID iid, LPOLESTR *names, UINT count, LCID, DISPID *ids) override {
        if (iid != IID_NULL) return DISP_E_UNKNOWNINTERFACE;
        if (!names || !ids || count == 0) return E_INVALIDARG;
        for (UINT index = 0; index < count; ++index) ids[index] = DISPID_UNKNOWN;
        if (names[0] && CompareStringOrdinal(names[0], -1, L"GetAbiVersion", -1, TRUE)
                == CSTR_EQUAL) {
            ids[0] = abiVersionId;
            if (count == 1) return S_OK;
        }
        return DISP_E_UNKNOWNNAME;
    }

    HRESULT STDMETHODCALLTYPE Invoke(
        DISPID id, REFIID iid, LCID, WORD flags, DISPPARAMS *args,
        VARIANT *result, EXCEPINFO *, UINT *) override {
        if (iid != IID_NULL) return DISP_E_UNKNOWNINTERFACE;
        if (id != abiVersionId || !(flags & DISPATCH_METHOD)) return DISP_E_MEMBERNOTFOUND;
        if (!args) return E_INVALIDARG;
        if (args->cNamedArgs != 0) return DISP_E_NONAMEDARGS;
        if (args->cArgs != 0) return DISP_E_BADPARAMCOUNT;
        if (result) {
            VariantInit(result);
            result->vt = VT_I4;
            result->lVal = static_cast<LONG>(GCaseGetAbiVersion());
        }
        return S_OK;
    }
};

class Factory final : public Counted<IClassFactory> {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
        *result = static_cast<IClassFactory *>(this);
        AddRef();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto *probe = new (std::nothrow) Probe();
        if (!probe) return E_OUTOFMEMORY;
        const HRESULT status = probe->QueryInterface(iid, result);
        probe->Release();
        return status;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock) ++serverLocks;
        else --serverLocks;
        return S_OK;
    }
};

} // namespace

uint32_t G_CASE_CALL GCaseGetAbiVersion(void) {
    return G_CASE_ABI_VERSION;
}

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **result) {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (clsid != probeClass) return CLASS_E_CLASSNOTAVAILABLE;
    auto *factory = new (std::nothrow) Factory();
    if (!factory) return E_OUTOFMEMORY;
    const HRESULT status = factory->QueryInterface(iid, result);
    factory->Release();
    return status;
}

extern "C" HRESULT WINAPI DllCanUnloadNow() {
    return liveObjects == 0 && serverLocks == 0 ? S_OK : S_FALSE;
}
