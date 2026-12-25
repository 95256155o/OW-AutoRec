# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param([ValidateSet("en","zh")][string]$UI="zh",
      [string]$OBS,[string]$Output,[ValidateSet("auto","en","zh")][string]$Language,
      [int]$TailSeconds,[int]$LimitMinutes,[string]$TestVideo,[switch]$PrepareOnly)
function Get-UiText([string]$Zh,[string]$En) {
    if ($UI -eq 'en') {return $En}
    return $Zh
}
$ErrorActionPreference='Stop'
if ($PrepareOnly -or $TestVideo) {
    & "$PSScriptRoot\Setup.ps1" @PSBoundParameters
    exit 0
}
$root = "$PSScriptRoot\runtime"
$exe = "$root\bin\64bit\obs64.exe"
$logs = "$root\config\obs-studio\logs"
function Write-State([string]$Message, [string]$Color='Gray') {
    Write-Host ("  {0:HH:mm:ss}  {1}" -f (Get-Date),$Message) -ForegroundColor $Color
}
function Find-Recorder {
    Get-Process -Name obs64 -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Select-Object -First 1
}
$Host.UI.RawUI.WindowTitle='OW AutoRec | ' + (Get-UiText '正在启动' 'Starting')
Write-Host (Get-UiText '  OW AutoRec   /   守望先锋自动录像' '  OW AutoRec   /   Overwatch match recorder') -ForegroundColor Cyan
Write-Host (Get-UiText '  最小化此窗口即可。退出录制工具请从系统托盘退出专用 OBS。' '  Minimize this window. To quit, exit the dedicated OBS instance from the system tray.')
$p=Find-Recorder
if (!$p) {
    Write-State (Get-UiText '正在准备 OBS 和识别插件…' 'Preparing OBS and match detection...') Cyan
    & "$PSScriptRoot\Setup.ps1" @PSBoundParameters
    $p=Find-Recorder
    if (!$p) { throw (Get-UiText '未找到专用 OBS 进程，启动可能已中断。' 'Could not find the dedicated OBS process. Startup may have failed.') }
} else {
    Write-State (Get-UiText '已连接现有实例，没有重复启动。' 'Connected to the running instance.') Cyan
}
Write-State "$(Get-UiText 'OBS 正在运行' 'OBS is running')  ·  PID $($p.Id)" Green
$dest=Get-Content -LiteralPath "$root\autorec.ini" -Encoding Unicode | Where-Object {$_ -like 'Output=*'}
if ($dest) { Write-State ((Get-UiText '录像目录  ' 'Recording folder  ')+$dest.Substring(7)) }
$since=$p.StartTime.AddSeconds(-2)
$reader=$null
$ready=$false
$video=$false
$record=$false
$failed=$false
$previous=''
$waited=0
try {
    while (!$p.HasExited) {
        if (!$reader) {
            $log=Get-ChildItem -LiteralPath $logs -Filter '*.txt' -File -ErrorAction SilentlyContinue |
                Where-Object {$_.CreationTime -ge $since} | Sort-Object LastWriteTime -Descending | Select-Object -First 1
            if ($log) {
                $stream=[IO.File]::Open($log.FullName,'Open','Read',([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
                $reader=[IO.StreamReader]::new($stream,[Text.Encoding]::UTF8)
            }
        }
        if ($reader) {
            while ($null -ne ($line=$reader.ReadLine())) {
                switch -Regex ($line) {
                    '\[OW AutoRec\] ready' { $ready=$true; Write-State (Get-UiText '自动录制插件已就绪' 'Auto recording plugin ready') Green }
                    '\[OW AutoRec\] (Windows OCR|invalid output|no dedicated|event error|panel error)' { $failed=$true; Write-State $line Red }
                    "game-capture: 'OW2'.*(capture successful|capture started)" { $video=$true }
                    "game-capture: 'OW2'.*(capture stopped|capture freed)|\[OW AutoRec\] cue NO_VIDEO" { $video=$false }
                    '\[OW AutoRec\] cue (MAP|START|NONE|LOBBY|WIN|LOSS|DRAW|POST)' { $video=$true }
                    '\[OW AutoRec\] requesting recording' { Write-State (Get-UiText '已请求录制，等待 OBS 确认…' 'Recording requested. Waiting for OBS...') Yellow }
                    '\[OW AutoRec\] stop key Ctrl' { Write-State (Get-UiText '按 Ctrl + Alt + F9 停止并保存本局' 'Press Ctrl + Alt + F9 to stop and save this match.') Cyan }
                    '\[OW AutoRec\] stop key unavailable' { Write-State (Get-UiText '停止热键不可用，请点 OBS 的停止录制。' 'Hotkey unavailable. Use Stop Recording in OBS.') Yellow }
                    '==== Recording Start ' { $record=$true; Write-State (Get-UiText '● OBS 已开始录像' 'REC   OBS started recording') Red }
                    '==== Recording Stop ' { $record=$false; Write-State (Get-UiText '录像已结束' 'Recording stopped') Cyan }
                    '\[OW AutoRec\] stopping \((.+)\)' { Write-State ((Get-UiText '正在保存  ' 'Saving  ')+$Matches[1]) Cyan }
                    '\[OW AutoRec\] saved (.+)$' { Write-State ((Get-UiText '已保存  ' 'Saved  ')+$Matches[1]) Green }
                    '\[OW AutoRec\] rename failed' { Write-State (Get-UiText '重命名失败，原文件已保留。' 'Rename failed. Original file kept.') Yellow }
                }
            }
        }
        $color='Yellow'
        if ($record) {
            $state=(Get-UiText '● 正在录像' 'REC   Recording'); $color='Red'
            if (!$video) { $state+=(Get-UiText '  ·  未检测到游戏画面' '  /  Game video missing') }
        } elseif ($failed) { $state=(Get-UiText '插件异常，请检查 OBS 日志' 'Plugin error. Check the OBS log.'); $color='Red' }
        elseif (!$ready -and $waited -ge 20) { $state=(Get-UiText '尚未收到插件就绪信号，请查看托盘中的 OBS 和日志' 'Plugin still starting. Check OBS in the tray and its log.') }
        elseif (!$ready) { $state=(Get-UiText '正在等待插件就绪' 'Waiting for the plugin') }
        elseif (!$video) { $state=(Get-UiText '插件已就绪  ·  等待游戏画面  ·  未录制' 'Plugin ready  /  Waiting for video  /  Not recording') }
        else { $state=(Get-UiText '已捕获游戏画面  ·  等待开局  ·  未录制' 'Video detected  /  Waiting for a match  /  Not recording'); $color='Green' }
        if ($previous -ne $state) {
            $Host.UI.RawUI.WindowTitle="OW AutoRec | $state"
            Write-State $state $color
            $previous=$state
        }
        $waited++
        Start-Sleep -Seconds 1
    }
} finally { if ($reader) {$reader.Dispose()} }
$Host.UI.RawUI.WindowTitle='OW AutoRec | ' + (Get-UiText '已退出' 'Closed')
if (!$ready) {throw "$(Get-UiText 'OBS 在插件就绪前退出。日志目录' 'OBS quit before the plugin was ready. Log folder') $logs"}
Write-State (Get-UiText '专用 OBS 已退出。' 'Dedicated OBS closed.') Yellow
Start-Sleep -Seconds 2
