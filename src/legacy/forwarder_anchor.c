/* Preserve the old names and ordinals while sharing one loaded GCase module.
 * Зберігаємо історичні імена й ординали та використовуємо спільний модуль GCase.
 */
#define G_CASE_FORWARD(name, ordinal) \
    __pragma(comment(linker, "/export:" #name "=g_case." #name ",@" #ordinal))

G_CASE_FORWARD(SetDictionary, 1)
G_CASE_FORWARD(GetExceptionsFileName, 2)
G_CASE_FORWARD(UpdateExceptions, 3)
G_CASE_FORWARD(SetMessageProc, 4)
G_CASE_FORWARD(SetStatusProc, 5)
G_CASE_FORWARD(GetFIOParts, 6)
G_CASE_FORWARD(GetSex, 7)
G_CASE_FORWARD(GetFullAppointmentPadeg, 8)
G_CASE_FORWARD(GetOfficePadeg, 9)
G_CASE_FORWARD(GetAppointmentPadeg, 10)
G_CASE_FORWARD(GetIFPadegFS, 11)
G_CASE_FORWARD(GetIFPadeg, 12)
G_CASE_FORWARD(GetFIOPadegFSAS, 13)
G_CASE_FORWARD(GetFIOPadegFS, 14)
G_CASE_FORWARD(GetFIOPadegAS, 15)
G_CASE_FORWARD(GetFIOPadeg, 16)
