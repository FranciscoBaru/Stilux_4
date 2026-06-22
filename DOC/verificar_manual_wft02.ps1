$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$doc = Join-Path $root "Manual_Puesta_en_Marcha_WFT-02.docx"
$assets = Join-Path $root "manual_assets"

Write-Host ("DOCX_EXISTS=" + (Test-Path $doc))
Write-Host ("DOCX_SIZE=" + (Get-Item $doc).Length)
Write-Host ("PNG_COUNT=" + @(Get-ChildItem $assets -Filter *.png).Count)

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($doc)
try {
  Write-Host ("DOCX_ENTRIES=" + $zip.Entries.Count)
  Write-Host ("EMBEDDED_PNG=" + @($zip.Entries | Where-Object { $_.FullName -like "word/media/*.png" }).Count)
  Write-Host ("HAS_DOCUMENT_XML=" + [bool]@($zip.Entries | Where-Object { $_.FullName -eq "word/document.xml" }).Count)
  $docEntry = @($zip.Entries | Where-Object { $_.FullName -eq "word/document.xml" })[0]
  $reader = New-Object System.IO.StreamReader($docEntry.Open())
  try {
    [xml]$xml = $reader.ReadToEnd()
    Write-Host ("DOCUMENT_XML_VALID=" + ($null -ne $xml.document))
    Write-Host ("CONTAINS_VOXCONFIG=" + $xml.OuterXml.Contains("/voxconfig"))
    Write-Host ("CONTAINS_WIFICONFIG=" + $xml.OuterXml.Contains("/wificonfig"))
    Write-Host ("CONTAINS_IP_SERVICE=" + $xml.OuterXml.Contains("IP_Service"))
  } finally {
    $reader.Dispose()
  }
  foreach ($entry in $zip.Entries) {
    Write-Host ("ENTRY=" + $entry.FullName)
  }
} finally {
  $zip.Dispose()
}
