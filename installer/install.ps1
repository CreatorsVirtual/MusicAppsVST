# MusicApps VST3 installer (Studio One 5 Professional, Windows 10/11 x64)
# Copies every *.vst3 bundle next to this script into C:\Program Files\Common Files\VST3,
# then refreshes each plugin's app page from the portable apps in ..\ (D:\MusicApps), so the
# plugin always runs the same build as the standalone app.
param([switch]$NoPause)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$apps = Split-Path -Parent $here                      # D:\MusicApps
$dest = Join-Path $env:CommonProgramFiles 'VST3'
$log  = Join-Path $here 'install-log.txt'

function Say($msg, $color = 'Gray') { Write-Host $msg -ForegroundColor $color; Add-Content -Path $log -Value $msg }
Set-Content -Path $log -Value ("MusicApps VST3 install  " + (Get-Date -Format 'yyyy-MM-dd HH:mm'))

# Where each plugin's app lives in the portable folder (plugin bundle -> html inside the bundle)
$sync = @{
  'ChopShop XT.vst3'          = @{ src = 'ChopShop-XT\ChopShop-XT.html';      name = 'ChopShop-XT.html' }
  'ChordLab XT.vst3'          = @{ src = 'ChordLab-XT\ChordLab-XT.html';      name = 'ChordLab-XT.html' }
  'STRATA-16.vst3'            = @{ src = 'STRATA16\STRATA16-Offline.html';    name = 'STRATA16-Offline.html' }
  'MPC Sample Companion.vst3' = @{ src = 'MPC-Sample-Companion\index.html';   name = 'MPC-Sample-Companion.html' }
  'Crate Lab.vst3'            = @{ src = 'Crate Lab\Crate Lab.html';         name = 'CrateLab.html' }
}

# 1. WebView2 runtime (ships with Windows 11 and current Windows 10; needed by the 4 app plugins)
$wv = $null
foreach ($k in @('HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}',
                 'HKLM:\SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}',
                 'HKCU:\SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}')) {
  try { $v = (Get-ItemProperty -Path $k -Name pv -ErrorAction Stop).pv; if ($v -and $v -ne '0.0.0.0') { $wv = $v; break } } catch {}
}
if ($wv) { Say "WebView2 runtime: $wv" 'Green' }
else {
  Say 'WebView2 runtime NOT found. Install it first (free, Microsoft):' 'Yellow'
  Say '  https://go.microsoft.com/fwlink/p/?LinkId=2124703   (Evergreen Bootstrapper)' 'Yellow'
  Say '  ToneVocal works without it; the five app plugins need it.' 'Yellow'
}

# 2. Copy bundles
New-Item -ItemType Directory -Force -Path $dest | Out-Null
$bundles = Get-ChildItem -Path $here -Directory -Filter '*.vst3'
if (-not $bundles) { Say "No .vst3 folders found in $here. Put the built plugins here first (see README.txt)." 'Red'; if (-not $NoPause) { Read-Host 'Press Enter' }; exit 1 }

foreach ($b in $bundles) {
  $target = Join-Path $dest $b.Name
  try {
    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Recurse -Force }
    Copy-Item -LiteralPath $b.FullName -Destination $target -Recurse -Force
    Say ("Installed  " + $b.Name) 'Green'
  } catch {
    Say ("FAILED     " + $b.Name + "  (close Studio One and run again)  " + $_.Exception.Message) 'Red'
    continue
  }

  # 3. Refresh the app page from the portable app folder, if present
  if ($sync.ContainsKey($b.Name)) {
    $srcHtml = Join-Path $apps $sync[$b.Name].src
    if (Test-Path -LiteralPath $srcHtml) {
      $appDir = Join-Path $target 'Contents\Resources\app'
      New-Item -ItemType Directory -Force -Path $appDir | Out-Null
      Copy-Item -LiteralPath $srcHtml -Destination (Join-Path $appDir $sync[$b.Name].name) -Force
      Say ("           app page synced from " + $srcHtml)
    } else {
      Say ("           (no $srcHtml - using the app copy built into the plugin)")
    }
  }
}

Say ''
Say 'Studio One 5: Options > Locations > VST Plug-Ins: make sure' 'Cyan'
Say "  $dest" 'Cyan'
Say 'is listed, tick "Scan at startup", Apply, restart Studio One.' 'Cyan'
Say 'Instruments > Creators Virtual: ChopShop XT, ChordLab XT, STRATA-16, MPC Sample Companion, Crate Lab.' 'Cyan'
Say 'Effects > Creators Virtual: ToneVocal.' 'Cyan'
Say "Log: $log"
if (-not $NoPause) { Read-Host 'Done. Press Enter to close' }
