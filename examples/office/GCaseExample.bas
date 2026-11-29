Attribute VB_Name = "GCaseExample"
Option Explicit

Public Function GCaseFullName(ByVal FullName As String, ByVal CaseNumber As Long) As String
    Dim Engine As Object
    Set Engine = CreateObject("Padeg_ua.Declension")
    GCaseFullName = Engine.GetFIOPadegFS(FullName, vbNullString, CaseNumber)
End Function

Public Sub GCaseExampleRun()
    Dim FullName As String
    Dim Engine As Object
    FullName = InputBox("Enter surname, given name and patronymic in nominative case.")
    If Len(FullName) = 0 Then Exit Sub
    Set Engine = CreateObject("Padeg_ua.Declension")
    MsgBox Engine.GetFIOPadegFS(FullName, vbNullString, 2)
End Sub
