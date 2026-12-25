# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param([ValidateSet("en","zh")][string]$UI="zh",
      [string]$OBS = "$env:ProgramFiles\obs-studio",
      [string]$Output = "",
      [ValidateSet("auto","en","zh")][string]$Language="auto",
      [ValidateRange(0,60)][int]$TailSeconds=0,
      [ValidateRange(5,180)][int]$LimitMinutes=60,
      [string]$TestVideo="",[switch]$PrepareOnly)
function Get-UiText([string]$Zh,[string]$En) {
    if ($UI -eq 'en') {return $En}
    return $Zh
}
$ErrorActionPreference="Stop"
if(!$Output){$Output="$PSScriptRoot\Recordings"}
$plugin="$PSScriptRoot\build\ow-autorec.dll"
$testMode=$TestVideo.Length -gt 0
$runtime="$PSScriptRoot\runtime"
if ($testMode) {
    $runtime="$PSScriptRoot\build\test-obs3"
    $Output="$PSScriptRoot\build\test-output"
    $TestVideo=(Resolve-Path -LiteralPath $TestVideo).Path
}
if (Get-Process -Name obs64 -ErrorAction SilentlyContinue) {throw (Get-UiText '请先退出正在运行的 OBS，避免重复捕获。' 'Exit the other OBS instance first to avoid a capture conflict.')}
if (!(Test-Path -LiteralPath $plugin)) {throw (Get-UiText '缺少 build\ow-autorec.dll，请先运行 build.cmd。' 'Missing build\ow-autorec.dll. Run build.cmd first.')}
if (!(Test-Path -LiteralPath "$OBS\bin\64bit\obs64.exe")) {
    throw (Get-UiText '找不到 OBS，请安装 OBS Studio 32.x 或指定 -OBS 路径。' 'Install OBS Studio 32.x or specify its folder with -OBS.')
}
$installed=Get-Item -LiteralPath "$OBS\bin\64bit\obs64.exe"
if($installed.VersionInfo.ProductVersion -notlike '32.*'){throw (Get-UiText '此版本需要 OBS Studio 32.x x64。' 'OBS Studio 32.x x64 is required.')}
$OBS=(Resolve-Path -LiteralPath $OBS).Path
$exe="$runtime\bin\64bit\obs64.exe"
$cfg="$runtime\config\obs-studio"
$profile="$cfg\basic\profiles\OWAutoRec"
$scenes="$cfg\basic\scenes"
$Output=[IO.Path]::GetFullPath($Output)
if ($Output -match "[\r\n]") {throw (Get-UiText '录像目录无效' 'Invalid recording folder')}
foreach($dir in @($Output,$profile,$scenes,"$runtime\obs-plugins\64bit")){
    [IO.Directory]::CreateDirectory($dir) | Out-Null
}
function Copy-ObsFiles([string]$Part) {
    & robocopy.exe "$OBS\$Part" "$runtime\$Part" /E /XJ /R:1 /W:1 /XF *.pdb *.lib /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) {throw "$(Get-UiText '复制失败' 'Could not copy') $Part"}
}
function Write-Config([string]$Path,[string]$Text) {
    [IO.File]::WriteAllText($Path,$Text,[Text.UTF8Encoding]::new($false))
}
$stamp="$runtime\.obs-version"
if (!(Test-Path $exe) -or !(Test-Path $stamp) -or (Get-Content $stamp -Raw) -ne $installed.VersionInfo.ProductVersion) {
    foreach($part in 'bin\64bit','data\libobs','data\obs-studio') {Copy-ObsFiles $part}
    $plugins=@('obs-ffmpeg','obs-outputs','obs-nvenc','obs-x264','win-wasapi','obs-transitions','rtmp-services','image-source')
    if(!$testMode){$plugins+='win-capture'}
    foreach($p in $plugins) {
        Copy-Item -LiteralPath "$OBS\obs-plugins\64bit\$p.dll" -Destination "$runtime\obs-plugins\64bit" -Force
        if(Test-Path "$OBS\data\obs-plugins\$p"){Copy-ObsFiles "data\obs-plugins\$p"}
    }
    Write-Config $stamp $installed.VersionInfo.ProductVersion
}
Copy-Item -LiteralPath $plugin -Destination "$runtime\obs-plugins\64bit" -Force
$level=@{auto=0;en=1;zh=2}[$Language]
$gameRunning = [bool](Get-Process -Name Overwatch -ErrorAction SilentlyContinue)
$panel = [int](!$testMode -and !$gameRunning)
[IO.File]::WriteAllText("$runtime\autorec.ini",@"
[AutoRec]
Output=$Output
Language=$level
UIEnglish=$([int]($UI -eq "en"))
TailSeconds=$TailSeconds
LimitMinutes=$LimitMinutes
ShowPanel=$panel
"@,[Text.Encoding]::Unicode)
Write-Config "$runtime\portable_mode.txt" ""
Write-Config "$cfg\global.ini" @"
[General]
LastVersion=536870916
EnableAutoUpdates=false
Language=$(if($UI -eq 'en'){'en-US'}else{'zh-CN'})
[Video]
Renderer=Direct3D 11
"@
Write-Config "$cfg\user.ini" @"
[General]
FirstRun=true
[Basic]
Profile=OW AutoRec
ProfileDir=OWAutoRec
SceneCollection=OW AutoRec
SceneCollectionFile=OWAutoRec.json
[BasicWindow]
PreviewEnabled=false
SysTrayEnabled=true
SysTrayWhenStarted=true
ShowMissingFilesDialog=false
"@
$dir=$Output.Replace('\','/')
Write-Config "$profile\basic.ini" @"
[General]
Name=OW AutoRec
[Output]
Mode=Simple
FilenameFormatting=OW-%CCYY-%MM-%DD_%hh-%mm-%ss
OverwriteIfExists=false
[SimpleOutput]
FilePath=$dir
RecFormat2=mkv
RecQuality=Small
RecEncoder=nvenc
RecAudioEncoder=aac
RecTracks=1
NVENCPreset2=p4
RecRB=false
[Video]
BaseCX=1920
BaseCY=1080
OutputCX=1920
OutputCY=1080
FPSType=0
FPSCommon=60
ColorFormat=NV12
ColorSpace=709
ColorRange=Partial
[Audio]
SampleRate=48000
ChannelSetup=Stereo
"@
$sourceId=[guid]::NewGuid().ToString()
$scene="OW AutoRec"
$type="game_capture"
$settings=@{window="Overwatch:TankWindowClass:Overwatch.exe";capture_mode="window";priority=2;capture_audio=$true;capture_cursor=$false;limit_framerate=$true}
if($testMode) {
    $type="ffmpeg_source"
    $settings=@{is_local_file=$true;local_file=$TestVideo.Replace('\','/');looping=$false;restart_on_activate=$true;close_when_inactive=$false}
}
$item=@{name="OW2";source_uuid=$sourceId;id=1;visible=$true;locked=$true;align=5;
    pos=@{x=0;y=0};scale=@{x=1;y=1};bounds_type=2;bounds_align=0;bounds=@{x=1920;y=1080}}
$sources=@(
    @{name=$scene;uuid=[guid]::NewGuid().ToString();id="scene";versioned_id="scene";settings=@{items=@($item);id_counter=1}},
    @{name="OW2";uuid=$sourceId;id=$type;versioned_id=$type;settings=$settings;mixers=1;volume=1.0;muted=$false}
)
$collection=@{name=$scene;current_scene=$scene;current_program_scene=$scene;scene_order=@(@{name=$scene});
    sources=$sources;resolution=@{x=1920;y=1080};version=1;groups=@();transitions=@();modules=@{}}
Write-Config "$scenes\OWAutoRec.json" ($collection | ConvertTo-Json -Depth 12)
if(!$PrepareOnly) {

    $process=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList '--portable','--minimize-to-tray','--disable-updater','--disable-missing-files-check' -WindowStyle Hidden -PassThru
    if($testMode){$process}
} else {Write-Host "Prepared $exe"}
