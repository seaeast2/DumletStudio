[CmdletBinding(DefaultParameterSetName='Card')]
param(
    [Parameter(Mandatory,ParameterSetName='Card')][ValidatePattern('^[A-Za-z]$')][string]$Drive,
    [Parameter(Mandatory,ParameterSetName='Test')][switch]$SelfTest,
    [Parameter(ParameterSetName='Card')][switch]$CreateGame,
    [Parameter(Mandatory)][string]$Archive
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
if ($SelfTest) {
    $game = Join-Path ([IO.Path]::GetTempPath()) ('LinkTest-' + [guid]::NewGuid())
    [void][IO.Directory]::CreateDirectory($game)
} else {
    $disk = [IO.DriveInfo]::new($Drive)
    if (!$disk.IsReady -or $disk.DriveType -ne 'Removable' -or $disk.DriveFormat -notin @('FAT','FAT32')) { throw 'Expected a removable FAT or FAT32 card.' }
    $game = Join-Path $disk.RootDirectory.FullName 'GAME'
    if (!$CreateGame -and !(Test-Path -LiteralPath $game -PathType Container)) { throw 'Missing GAME folder.' }
    if ($disk.AvailableFreeSpace -lt 4MB) { throw 'Free at least 4 MiB on the SD card.' }
}
$stage = Join-Path $game ('LinkTemp-' + [guid]::NewGuid())
try {
    $zip = [IO.Compression.ZipFile]::OpenRead($Archive)
    try {
        $names = @('DumletLink/Link.gpe','DumletLink/DumletLink.gpe','DumletLink/pair.key','DumletLink/icon.png','DumletLink/title.png','DumletLink/libsodium-LICENSE.txt','DumletLink.ini')
        $publish = @('DumletLink','DumletLink.ini')
        if ($zip.GetEntry('GAME/wick/wick.gpe')) {
            $names += @('wick/wick.gpe','wick/game.vm','wick/layout.bin','wick/levels.bin','wick/rig.bin','wick/lod.bin','wick/nodes.bin','wick/assets/tide.mesh','wick/assets/glyphs.bin','wick/FONT-LICENSE.txt','wick/WICK-FONT-LICENSE.txt')
            $names += @('wick.ini','wick/Play.gpe','wick/icon.png','wick/title.png','wick/lib/libglport.so.0','wick/lib/libopengles_lite.so')
            $publish = @('wick','wick.ini') + $publish
        }
        if ($zip.Entries.Count -ne $names.Count) { throw 'Unexpected archive contents.' }
        foreach ($item in $publish) {
            if (Test-Path -LiteralPath (Join-Path $game $item)) { throw "Already exists. No overwrite of $item" }
        }
        foreach ($name in $names) {
            $entry = $zip.GetEntry("GAME/$name")
            if (!$entry) { throw "Missing $name" }
            $out = Join-Path $stage $name
            [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($out))
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$out,$false)
            $stream = $entry.Open()
            try { $expected = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
            finally { $stream.Dispose() }
            if ((Get-FileHash -LiteralPath $out -Algorithm SHA256).Hash -ne $expected) { throw "Verification failed for $name" }
        }
        foreach ($item in $publish) {
            $from = Join-Path $stage $item
            $to = Join-Path $game $item
            if ($item -like '*.ini') { [IO.File]::Move($from,$to) }
            else { [IO.Directory]::Move($from,$to) }
        }
        Write-Output "Verified $($names.Count) files in $game (test=$($SelfTest.IsPresent))"
    } finally { $zip.Dispose() }
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    if ($SelfTest) { Remove-Item -LiteralPath $game -Recurse -Force }
}
