$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null=[Windows.Media.Capture.MediaCapture,Windows.Media.Capture,ContentType=WindowsRuntime]
$null=[Windows.Media.MediaProperties.ImageEncodingProperties,Windows.Media.MediaProperties,ContentType=WindowsRuntime]
$null=[Windows.Devices.Enumeration.DeviceInformation,Windows.Devices.Enumeration,ContentType=WindowsRuntime]
$null=[Windows.Storage.Streams.InMemoryRandomAccessStream,Windows.Storage.Streams,ContentType=WindowsRuntime]
function Wait-WinRt($op, [Type]$t) {
    $m=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'} | Select-Object -First 1
    if ($t){$task=$m.MakeGenericMethod($t).Invoke($null,@($op))}else{$task=([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq "AsTask" -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq "IAsyncAction"} | Select-Object -First 1).Invoke($null,@($op))}
    if(!$task.Wait(10000)){throw 'Camera timeout'}
    if ($t){$task.Result}
}
$dev=Wait-WinRt ([Windows.Devices.Enumeration.DeviceInformation]::FindAllAsync([Windows.Devices.Enumeration.DeviceClass]::VideoCapture)) ([Windows.Devices.Enumeration.DeviceInformationCollection])
$cam=$dev | Where-Object {$_.Name -match 'Teclast'} | Select-Object -First 1
if(!$cam){throw 'Teclast not found'}
$settings=[Windows.Media.Capture.MediaCaptureInitializationSettings]::new()
$settings.VideoDeviceId=$cam.Id
$settings.StreamingCaptureMode=[Windows.Media.Capture.StreamingCaptureMode]::Video
$c=[Windows.Media.Capture.MediaCapture]::new()
try {
    Wait-WinRt ($c.InitializeAsync($settings))
    $stream=[Windows.Storage.Streams.InMemoryRandomAccessStream]::new()
    Wait-WinRt ($c.CapturePhotoToStreamAsync([Windows.Media.MediaProperties.ImageEncodingProperties]::CreateJpeg(),$stream))
    $stream.Seek(0)
    $file=[IO.File]::Create("$PSScriptRoot\screen_$(Get-Date -Format yyyyMMdd_HHmmss).jpg")
    try { [System.IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($stream).CopyTo($file); $file.Name } finally {$file.Dispose()}
}finally{$c.Dispose()}
