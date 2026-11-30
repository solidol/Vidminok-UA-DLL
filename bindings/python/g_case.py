"""Windows ctypes bindings for the GCase UTF-16 C ABI."""

import ctypes
from pathlib import Path

ABI_VERSION = 1
OK = 0
BUFFER_TOO_SMALL = 3
SEX_AUTO, SEX_MALE, SEX_FEMALE = range(3)
NOMINATIVE, GENITIVE, DATIVE, ACCUSATIVE, INSTRUMENTAL, LOCATIVE, VOCATIVE = range(1, 8)
SURNAME, GIVEN_NAME, PATRONYMIC = range(1, 4)
POSITION, UNIT = range(1, 3)
FORM_GIVEN, FORM_SURNAME, FORM_PATRONYMIC, FORM_POSITION, FORM_UNIT = range(1, 6)
NUMBER_SINGULAR, NUMBER_PLURAL = range(1, 3)


def load(dll_path):
    """Load the DLL by absolute path and declare every public export."""
    dll = ctypes.WinDLL(str(Path(dll_path).resolve(strict=True)))
    # Windows wchar_t matches the ABI's UTF-16 code unit width.
    # У Windows ширина wchar_t збігається з одиницею UTF-16 в ABI.
    text = ctypes.c_wchar_p
    i32, u32 = ctypes.c_int32, ctypes.c_uint32
    output = ctypes.POINTER(ctypes.c_wchar)
    required = ctypes.POINTER(u32)
    signatures = {
        "GCaseGetAbiVersion": (u32, ()),
        "GCaseDeclineGivenNameW": (i32, (text, i32, i32, output, u32, required)),
        "GCaseDeclinePatronymicW": (i32, (text, i32, i32, output, u32, required)),
        "GCaseDeclineSurnameW": (i32, (text, i32, i32, output, u32, required)),
        "GCaseDeclineFullNameW": (i32, (text, i32, i32, output, u32, required)),
        "GCaseGetFullNamePartW": (i32, (text, i32, output, u32, required)),
        "GCaseInferPatronymicSexW": (i32, (text, ctypes.POINTER(i32))),
        "GCaseDeclineOrganizationW": (i32, (text, i32, i32, output, u32, required)),
        "GCaseReloadExceptionsW": (i32, (text,)),
    }
    for name, (result, arguments) in signatures.items():
        function = getattr(dll, name)
        function.restype = result
        function.argtypes = arguments
    forms = getattr(dll, "GCaseDeclineFormsW", None)
    if forms is not None:
        forms.restype = i32
        forms.argtypes = (text, i32, i32, i32, i32, output, u32, required)
    if dll.GCaseGetAbiVersion() != ABI_VERSION:
        raise RuntimeError("Incompatible GCase ABI")
    return dll


def read_text(function, *inputs):
    """Call a GCase buffer export and return its Unicode result."""
    required = ctypes.c_uint32()
    status = function(*inputs, None, 0, ctypes.byref(required))
    if status != OK:
        raise RuntimeError(f"GCase status {status}")
    while required.value:
        output = ctypes.create_unicode_buffer(required.value)
        status = function(*inputs, output, len(output), ctypes.byref(required))
        if status == OK:
            return output.value
        if status != BUFFER_TOO_SMALL or required.value <= len(output):
            raise RuntimeError(f"GCase status {status}")
    raise RuntimeError("GCase returned zero output capacity")
