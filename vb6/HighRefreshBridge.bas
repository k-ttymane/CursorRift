Attribute VB_Name = "HighRefreshBridge"
Option Explicit

' 32-bit classic VB6, not VB.NET/VBA7. This module is an integration skeleton.
' Keep highrefresh.dll in the application's trusted installation directory.
' All calls must originate on the same UI thread. Never use End or IDE Reset
' while the native worker is running. Do not pump messages in RefreshTick.
Public Declare Function HS_Start Lib "highrefresh.dll" _
    (ByVal Hz As Long, ByVal CallbackAddress As Long) As Long
Public Declare Function HS_Stop Lib "highrefresh.dll" () As Long
Public Declare Function HS_Status Lib "highrefresh.dll" () As Long
Public Declare Function HS_LastError Lib "highrefresh.dll" () As Long
Public Declare Function HS_Skipped Lib "highrefresh.dll" () As Long

Private mCallbackError As Long

Public Function StartNativeRefresh(ByVal LowRefresh As Boolean) As Boolean
    Dim Hz As Long
    If LowRefresh Then
        Hz = 10
    Else
        Hz = 144
    End If
    mCallbackError = 0
    StartNativeRefresh = (HS_Start(Hz, AddressOf RefreshTick) <> 0)
End Function

Public Sub RefreshTick()
    On Error GoTo Failed
    If mCallbackError <> 0 Then Exit Sub
    ' DEVELOPER INTEGRATION POINT: replace this comment with a call into
    ' the actual existing UI-thread overlay update procedure. No DoEvents,
    ' modal dialogs, shutdown, or callback registration here.
    Exit Sub
Failed:
    mCallbackError = Err.Number
    ' Return to the native WndProc. Report and stop later on the UI thread.
End Sub

Public Function RefreshCallbackError() As Long
    RefreshCallbackError = mCallbackError
End Function
