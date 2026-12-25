' SPDX-License-Identifier: GPL-2.0-or-later
Option Explicit
Dim shell, files
Set shell = CreateObject("WScript.Shell")
Set files = CreateObject("Scripting.FileSystemObject")
shell.CurrentDirectory = files.GetParentFolderName(WScript.ScriptFullName)
shell.Run "%ComSpec% /d /c Start.cmd", 1, False
