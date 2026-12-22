# Update only the receiver on an existing, paired FAT card. Keep the old executable.
param(
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z]$')][string]$Drive,
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$Key,
    [switch]$Probe
)
$ErrorActionPreference='Stop'
$disk=[IO.DriveInfo]::new($Drive)
if (!$disk.IsReady -or $disk.DriveType -ne 'Removable' -or $disk.DriveFormat -notin @('FAT','FAT32')) {
    throw 'Expected a removable FAT or FAT32 SD card.'
}
$dir=Join-Path $disk.RootDirectory.FullName 'GAME\DumletLink'
$receiver=Join-Path $dir 'DumletLink.gpe'
$keyFile=Join-Path $dir 'pair.key'
function FileHash([string]$File) { (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash }
if ((Get-Item -LiteralPath $keyFile).Length -ne 32 -or (FileHash $keyFile) -ne (FileHash $Key)) {
    throw 'Not paired with this PC.'
}
if (!(Test-Path -LiteralPath (Join-Path $dir 'Link.gpe')) -or (Test-Path -LiteralPath (Join-Path $dir 'pending'))) {
    throw 'Missing launcher or unfinished Link transaction.'
}
function StageFile([string]$Name,[string]$Destination) {
    $src=Join-Path $Build $Name
    $bytes=[IO.File]::ReadAllBytes($src)
    if ($bytes.Length -lt 52 -or [BitConverter]::ToString($bytes,0,6) -ne '7F-45-4C-46-01-01' -or [BitConverter]::ToUInt16($bytes,18) -ne 40) {
        throw "Expected ARM32 ELF in $Name"
    }
    [IO.File]::Copy($src,$Destination)
    if ((FileHash $src) -ne (FileHash $Destination)) {throw "Copy failed for $Name"}
}
$oldHash=FileHash $receiver
$stamp=[guid]::NewGuid().ToString('N')
$tmp=Join-Path $dir "receiver-$stamp.tmp"
$backup=Join-Path $dir "receiver-$stamp.bak"
$probeDir=Join-Path $dir 'apps\gles-probe'
$app=Join-Path $probeDir 'app.gpe'
$newApp=$false
try {
    StageFile 'DumletLink.gpe' $tmp
    if ($Probe) {
        if (Test-Path -LiteralPath $app) {
            if ((FileHash $app) -ne (FileHash (Join-Path $Build 'gles-probe.gpe'))) {throw 'Probe exists. Update via Link.'}
        } else {
            [void][IO.Directory]::CreateDirectory($probeDir)
            $appTmp=Join-Path $probeDir "$stamp.tmp"
            StageFile 'gles-probe.gpe' $appTmp
            [IO.File]::Move($appTmp,$app)
            $newApp=$true
        }
    }
    if ((FileHash $tmp) -ne $oldHash) {
        [IO.File]::Move($receiver,$backup)
        try {
            [IO.File]::Move($tmp,$receiver)
            if ((FileHash $receiver) -ne (FileHash (Join-Path $Build 'DumletLink.gpe')) -or (FileHash $backup) -ne $oldHash) {
                throw 'Receiver verification failed'
            }
        } catch {
            if ([IO.File]::Exists($receiver)) {[IO.File]::Move($receiver,$tmp)}
            [IO.File]::Move($backup,$receiver)
            throw
        }
        Write-Output "Original receiver saved to $backup"
    }
    Write-Output "Verified $receiver"
    if ($Probe) {Write-Output "Verified $app"}
} catch {
    if ($newApp) {[IO.File]::Delete($app)}
    throw
} finally {
    if ($appTmp) {[IO.File]::Delete($appTmp)}
    [IO.File]::Delete($tmp)
}
