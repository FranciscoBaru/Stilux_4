$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$assetDir = Join-Path $root "manual_assets"
$docxPath = Join-Path $root "Manual_Puesta_en_Marcha_WFT-02.docx"
$tmpDir = Join-Path $root "_manual_docx_tmp"

if (Test-Path $assetDir) { Remove-Item $assetDir -Recurse -Force }
if (Test-Path $tmpDir) { Remove-Item $tmpDir -Recurse -Force }
if (Test-Path $docxPath) { Remove-Item $docxPath -Force }

New-Item -ItemType Directory -Path $assetDir | Out-Null
New-Item -ItemType Directory -Path $tmpDir | Out-Null

Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

function New-Bitmap($name, $title, $subtitle, $sections) {
  $path = Join-Path $assetDir $name
  $bmp = New-Object System.Drawing.Bitmap 1200, 720
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $bg = [System.Drawing.ColorTranslator]::FromHtml("#0f172a")
  $card = [System.Drawing.ColorTranslator]::FromHtml("#1e293b")
  $line = [System.Drawing.ColorTranslator]::FromHtml("#60a5fa")
  $text = [System.Drawing.ColorTranslator]::FromHtml("#e2e8f0")
  $muted = [System.Drawing.ColorTranslator]::FromHtml("#94a3b8")
  $ok = [System.Drawing.ColorTranslator]::FromHtml("#10b981")
  $warn = [System.Drawing.ColorTranslator]::FromHtml("#f59e0b")
  $g.Clear($bg)

  $fontTitle = New-Object System.Drawing.Font "Segoe UI", 30, ([System.Drawing.FontStyle]::Bold)
  $fontSub = New-Object System.Drawing.Font "Segoe UI", 15, ([System.Drawing.FontStyle]::Regular)
  $fontHead = New-Object System.Drawing.Font "Segoe UI", 18, ([System.Drawing.FontStyle]::Bold)
  $fontText = New-Object System.Drawing.Font "Segoe UI", 14, ([System.Drawing.FontStyle]::Regular)
  $brushText = New-Object System.Drawing.SolidBrush $text
  $brushMuted = New-Object System.Drawing.SolidBrush $muted
  $brushLine = New-Object System.Drawing.SolidBrush $line
  $brushCard = New-Object System.Drawing.SolidBrush $card
  $penLine = New-Object System.Drawing.Pen $line, 3
  $penOk = New-Object System.Drawing.Pen $ok, 3
  $penWarn = New-Object System.Drawing.Pen $warn, 3

  $g.DrawString($title, $fontTitle, $brushLine, 44, 32)
  $g.DrawString($subtitle, $fontSub, $brushMuted, 48, 82)

  $x = 60
  $y = 140
  $w = 1080
  foreach ($s in $sections) {
    $h = [int]$s.Height
    $rect = New-Object System.Drawing.Rectangle $x, $y, $w, $h
    $g.FillRectangle($brushCard, $rect)
    $g.DrawRectangle($penLine, $rect)
    $g.DrawString($s.Title, $fontHead, $brushText, ($x + 24), ($y + 18))
    $ty = $y + 58
    foreach ($lineText in $s.Lines) {
      $g.DrawString($lineText, $fontText, $brushMuted, ($x + 30), $ty)
      $ty += 28
    }
    $y += $h + 24
  }

  $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose()
  $bmp.Dispose()
  return $path
}

$images = @()
$images += New-Bitmap "01_conexion_general.png" "Conexion general WFT-02" "Placa, cartel, red local y modo Service" @(
  @{ Title="Elementos"; Height=126; Lines=@("WFT-02 alimentada y conectada al cartel por RS-485.", "Router o red local para operacion normal.", "Red Service/easyRep para servicio tecnico y configuracion.") },
  @{ Title="Accesos"; Height=126; Lines=@("Red local: http://<IP-del-ESP32>/", "Modo Service: http://192.10.10.1/ si DataRep.repIP conserva el valor por defecto.", "Panel oculto de repetidor: /wificonfig") },
  @{ Title="Seguridad"; Height=126; Lines=@("/ota y /voxconfig piden contrasena siempre al ingresar.", "/debug pide clave OTA; /easyrep/debug queda para servicio tecnico.", "No registrar contrasenas reales en capturas ni documentos.") }
)
$images += New-Bitmap "02_flujo_puesta_marcha.png" "Flujo de puesta en marcha" "Secuencia recomendada desde el encendido hasta la prueba final" @(
  @{ Title="1. Encender"; Height=100; Lines=@("Alimentar la WFT-02 y esperar el arranque del firmware.") },
  @{ Title="2. Conectar"; Height=100; Lines=@("Entrar por red local o por red Service si se requiere servicio tecnico.") },
  @{ Title="3. Configurar"; Height=126; Lines=@("Verificar dashboard, configurar easyRep si aplica y entrar a /voxconfig.", "Guardar productos y modo automatico/manual por linea.") },
  @{ Title="4. Validar"; Height=100; Lines=@("Consultar precios, probar RS-485 y revisar logs sanitizados si hace falta.") }
)
$images += New-Bitmap "03_dashboard_principal.png" "Dashboard principal" "Vista operativa del cartel WFT-02" @(
  @{ Title="Panel de precios"; Height=126; Lines=@("Muestra las lineas configuradas y los valores activos.", "Permite consultar precios y probar la comunicacion RS-485.") },
  @{ Title="Telemetria"; Height=126; Lines=@("Estado WiFi, uptime, comunicacion RS-485/VOX y contadores.", "El acceso a Debug no se muestra en el dashboard principal.") },
  @{ Title="Acciones visibles"; Height=126; Lines=@("Actualizacion OTA y Configuracion VOX quedan disponibles.", "Ambas funciones solicitan contrasena al ingresar.") }
)
$images += New-Bitmap "04_easyrep_wificonfig.png" "Panel easyRep /wificonfig" "Configuracion del repetidor Service" @(
  @{ Title="Estado"; Height=110; Lines=@("Indica si el repetidor esta activo y cuantos clientes hay conectados.") },
  @{ Title="Configuracion"; Height=160; Lines=@("SSID del repetidor, contrasena, IP del AP, canal, maximo de clientes y deviceId.", "Los datos base se cargan desde CARTELES.DataRep.", "Los cambios se replican en DataRep y se auditan en LogRep.") },
  @{ Title="IP_Service"; Height=130; Lines=@("El repetidor arranca siempre con el ESP32.", "IP_Service=1 lo mantiene permanente.", "IP_Service=0 permite apagado por inactividad.") }
)
$images += New-Bitmap "05_voxconfig.png" "Configuracion /voxconfig" "Productos, modo automatico y precio manual por linea" @(
  @{ Title="Login"; Height=90; Lines=@("Siempre solicita contrasena al ingresar.") },
  @{ Title="Tabla de lineas"; Height=170; Lines=@("Nombre visible del producto.", "Producto VOX 0-9: 0 equivale a Ninguno/desactivado.", "Automatico: toma datos de base. Manual: permite cargar precio local.") },
  @{ Title="Miles y precio"; Height=130; Lines=@("La opcion Miles interpreta el punto como separador de miles.", "Sin Miles, el punto se usa libremente como decimal.") }
)
$images += New-Bitmap "06_ipservice_inactividad.png" "IP_Service e inactividad" "Reglas de apagado automatico del repetidor" @(
  @{ Title="Arranque"; Height=100; Lines=@("El repetidor Service arranca siempre junto con el ESP32.") },
  @{ Title="IP_Service = 1"; Height=100; Lines=@("Modo permanente: no se apaga por inactividad.") },
  @{ Title="IP_Service = 0"; Height=160; Lines=@("Sin clientes desde arranque: apagado a los 15 minutos.", "Si hubo clientes y luego quedan 0: apagado a los 30 minutos.", "Si el debug muestra clientes:1, el temporizador no apaga el AP.") }
)

function XmlEscape($s) {
  return [System.Security.SecurityElement]::Escape([string]$s)
}

$script:body = New-Object System.Collections.Generic.List[string]
$script:relIndex = 1
$script:rels = New-Object System.Collections.Generic.List[string]

function Add-Paragraph($text, $style = $null) {
  $t = XmlEscape $text
  if ($style) {
    $script:body.Add("<w:p><w:pPr><w:pStyle w:val=`"$style`"/></w:pPr><w:r><w:t xml:space=`"preserve`">$t</w:t></w:r></w:p>")
  } else {
    $script:body.Add("<w:p><w:r><w:t xml:space=`"preserve`">$t</w:t></w:r></w:p>")
  }
}

function Add-Bullet($text) {
  $t = XmlEscape $text
  $script:body.Add("<w:p><w:pPr><w:pStyle w:val=`"ListParagraph`"/><w:numPr><w:ilvl w:val=`"0`"/><w:numId w:val=`"1`"/></w:numPr></w:pPr><w:r><w:t xml:space=`"preserve`">$t</w:t></w:r></w:p>")
}

function Add-Image($path, $caption) {
  $fileName = Split-Path -Leaf $path
  $rid = "rIdImg$($script:relIndex)"
  $script:relIndex++
  $script:rels.Add("<Relationship Id=`"$rid`" Type=`"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image`" Target=`"media/$fileName`"/>")
  $cx = 5486400
  $cy = 3291840
  $descr = XmlEscape $caption
  $script:body.Add("<w:p><w:r><w:drawing><wp:inline distT=`"0`" distB=`"0`" distL=`"0`" distR=`"0`" xmlns:wp=`"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing`"><wp:extent cx=`"$cx`" cy=`"$cy`"/><wp:docPr id=`"$($script:relIndex + 100)`" name=`"$descr`"/><a:graphic xmlns:a=`"http://schemas.openxmlformats.org/drawingml/2006/main`"><a:graphicData uri=`"http://schemas.openxmlformats.org/drawingml/2006/picture`"><pic:pic xmlns:pic=`"http://schemas.openxmlformats.org/drawingml/2006/picture`"><pic:nvPicPr><pic:cNvPr id=`"0`" name=`"$descr`"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=`"$rid`"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=`"0`" y=`"0`"/><a:ext cx=`"$cx`" cy=`"$cy`"/></a:xfrm><a:prstGeom prst=`"rect`"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>")
  Add-Paragraph $caption "Caption"
}

function Write-Utf8File($path, $content) {
  $utf8 = New-Object System.Text.UTF8Encoding $false
  [System.IO.File]::WriteAllText($path, $content, $utf8)
}

Add-Paragraph "Manual de puesta en marcha WFT-02" "Title"
Add-Paragraph "Guia operativa para instalacion, configuracion WiFi, modo Service/easyRep, OTA, diagnostico y configuracion de productos en /voxconfig."
Add-Paragraph "Documento generado a partir del firmware y rutas internas actuales. No incluye contrasenas reales, MACs, IPs privadas de clientes ni datos sensibles."
Add-Image $images[0] "Figura 1. Conexion general de la placa WFT-02."

Add-Paragraph "1. Alcance y requisitos previos" "Heading1"
Add-Paragraph "Este manual describe la puesta en marcha de la placa WFT-02 para carteleria de precios. Cubre el acceso por red local, el modo de servicio Service/easyRep, la configuracion OTA y la configuracion de productos VOX."
Add-Bullet "Placa WFT-02 alimentada correctamente."
Add-Bullet "Cartel conectado por RS-485."
Add-Bullet "PC, notebook o celular con WiFi y navegador web."
Add-Bullet "Clave OTA/administrativa para ingresar a /ota y /voxconfig."
Add-Bullet "Acceso a la red local o al AP de servicio Service."

Add-Paragraph "2. Primer arranque y acceso WiFi" "Heading1"
Add-Image $images[1] "Figura 2. Flujo recomendado de puesta en marcha."
Add-Paragraph "Al energizar la placa, el firmware intenta utilizar las credenciales WiFi guardadas. Si el equipo ya esta conectado a la red local, se accede desde el navegador usando la IP asignada al ESP32."
Add-Bullet "Acceso normal: http://<IP-del-ESP32>/"
Add-Bullet "Modo servicio: conectarse a la red Service y abrir http://192.10.10.1/ si no se modifico DataRep.repIP."
Add-Bullet "Si DataRep.repIP fue modificado, usar esa IP como base del modo servicio."
Add-Bullet "El repetidor Service arranca siempre con el ESP32. IP_Service no define el arranque, sino si queda permanente o si puede apagarse por inactividad."

Add-Paragraph "3. Dashboard principal" "Heading1"
Add-Image $images[2] "Figura 3. Areas principales del dashboard operativo."
Add-Paragraph "El dashboard principal muestra los precios, estado de comunicacion y acciones operativas. Desde alli se puede consultar el cartel, probar RS-485, entrar a OTA o a Configuracion VOX."
Add-Bullet "El boton Debug no se muestra en el dashboard principal; el debug es solo para diagnostico."
Add-Bullet "/ota pide contrasena siempre al ingresar."
Add-Bullet "/voxconfig pide contrasena siempre al ingresar."

Add-Paragraph "4. Configuracion del repetidor Service/easyRep" "Heading1"
Add-Image $images[3] "Figura 4. Panel easyRep disponible desde /wificonfig."
Add-Paragraph "El panel de configuracion del repetidor se abre manualmente desde /wificonfig o /easyrep. No tiene acceso visible desde el dashboard principal."
Add-Bullet "SSID del repetidor: nombre de la red de servicio, por defecto Service."
Add-Bullet "Contrasena: clave de la red Service; debe tener al menos 8 caracteres si se usa seguridad."
Add-Bullet "IP del AP repetidor: por defecto 192.10.10.1."
Add-Bullet "Canal WiFi: se recomienda Auto salvo diagnostico especifico."
Add-Bullet "Max clientes: limite de dispositivos conectados al AP."
Add-Bullet "DeviceId: identificador del modo easyRep."
Add-Paragraph "Los datos se cargan desde CARTELES.DataRep. Si no existe registro, el firmware crea uno con valores por defecto. Cada actualizacion se registra en CARTELES.LogRep."

Add-Paragraph "5. Semantica de IP_Service" "Heading1"
Add-Image $images[5] "Figura 5. Decision de permanencia e inactividad del repetidor."
Add-Bullet "IP_Service = 1: el repetidor queda permanente y no se apaga por inactividad."
Add-Bullet "IP_Service = 0: el repetidor puede apagarse automaticamente."
Add-Bullet "Sin clientes desde el arranque: apagado luego de 15 minutos."
Add-Bullet "Si hubo clientes y luego quedan 0: apagado luego de 30 minutos sin clientes."
Add-Bullet "Si el debug indica clientes:1, aun hay un equipo asociado y el apagado no corresponde."

Add-Paragraph "6. OTA y administracion" "Heading1"
Add-Paragraph "El panel OTA se abre en /ota y siempre solicita contrasena al ingresar. Luego de validar, el panel permite subir firmware .bin, reiniciar, restaurar de fabrica y configurar IP fija o DHCP."
Add-Bullet "Usar solo archivos .bin generados para la placa WFT-02."
Add-Bullet "No cortar alimentacion durante la actualizacion."
Add-Bullet "Las acciones internas de /ota requieren la cookie creada por el login."
Add-Bullet "El reset de fabrica borra configuraciones y reinicia el dispositivo."

Add-Paragraph "7. Configuracion de productos en /voxconfig" "Heading1"
Add-Image $images[4] "Figura 6. Campos principales de /voxconfig."
Add-Paragraph "La ruta /voxconfig siempre pide contrasena al ingresar. Una vez validada, permite editar las lineas del cartel y su relacion con productos VOX."
Add-Bullet "Nombre: etiqueta visible de la linea, por ejemplo Nafta Super."
Add-Bullet "Producto VOX: valores 1 a 9 vinculan la linea con el producto VOX correspondiente."
Add-Bullet "Producto VOX 0: deja la linea como Ninguno/desactivado."
Add-Bullet "Automatico activo: la linea se actualiza desde base/remoto."
Add-Bullet "Automatico desactivado: permite precio manual local."
Add-Bullet "Miles activo: el punto se interpreta como separador de miles, por ejemplo 1.234."
Add-Bullet "Sin Miles: el punto se usa libremente como decimal."
Add-Paragraph "Ejemplos de configuracion:"
Add-Bullet "Linea automatica: nombre cargado, Producto VOX 1-9, Automatico marcado."
Add-Bullet "Linea manual: Automatico desmarcado, precio manual cargado y guardado."
Add-Bullet "Linea desactivada: Producto VOX 0 y etiqueta acorde al uso operativo."

Add-Paragraph "8. Diagnostico" "Heading1"
Add-Paragraph "El firmware dispone de dos accesos de debug web sanitizado."
Add-Bullet "/debug: pide clave OTA y se usa desde red local."
Add-Bullet "/easyrep/debug: no pide clave y esta pensado para servicio tecnico en modo Service."
Add-Bullet "Los logs no deben mostrar contrasenas, MAC, IP local, SSID, URLs remotas ni consultas SQL completas."
Add-Bullet "Para verificar apagado automatico del repetidor, observar clientes, usoPrevio, transcurrido y limite."

Add-Paragraph "9. Puesta en marcha recomendada" "Heading1"
Add-Bullet "1. Alimentar la placa y verificar que el cartel este conectado por RS-485."
Add-Bullet "2. Conectarse por red local o por Service."
Add-Bullet "3. Abrir el dashboard principal y confirmar precios/telemetria."
Add-Bullet "4. Entrar a /wificonfig si se debe configurar el repetidor."
Add-Bullet "5. Entrar a /voxconfig, cargar productos y guardar."
Add-Bullet "6. Ejecutar Test RS485 y consultar precios."
Add-Bullet "7. Revisar /debug o /easyrep/debug solo si se requiere diagnostico."

Add-Paragraph "10. Solucion de problemas" "Heading1"
Add-Bullet "No aparece Service: verificar alimentacion, reinicio y que el firmware haya arrancado correctamente."
Add-Bullet "No responde 192.10.10.1: confirmar que el equipo esta conectado a la red Service y que DataRep.repIP no fue cambiado."
Add-Bullet "/debug muestra 403: ingresar nuevamente por /debug con clave OTA para crear una sesion valida."
Add-Bullet "/voxconfig pide contrasena siempre: es el comportamiento esperado."
Add-Bullet "El repetidor no se apaga a los 15 minutos: revisar si hubo clientes conectados; si hubo uso previo aplica el limite de 30 minutos."
Add-Bullet "El debug muestra clientes:1: todavia hay un dispositivo asociado a Service."

Add-Paragraph "11. Rutas principales" "Heading1"
Add-Bullet "/ - Dashboard principal."
Add-Bullet "/wificonfig - Panel oculto de configuracion del repetidor Service/easyRep."
Add-Bullet "/easyrep - Dashboard easyRep."
Add-Bullet "/voxconfig - Configuracion de productos, con contrasena obligatoria."
Add-Bullet "/ota - OTA y administracion, con contrasena obligatoria."
Add-Bullet "/debug - Debug local con clave OTA."
Add-Bullet "/easyrep/debug - Debug de servicio sin clave."

$contentTypes = @"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Default Extension="png" ContentType="image/png"/>
  <Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
  <Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>
  <Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>
</Types>
"@

$relsRoot = @"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>
</Relationships>
"@

$docRels = "<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><Relationships xmlns=`"http://schemas.openxmlformats.org/package/2006/relationships`"><Relationship Id=`"rIdStyles`" Type=`"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles`" Target=`"styles.xml`"/><Relationship Id=`"rIdNumbering`" Type=`"http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering`" Target=`"numbering.xml`"/>$($script:rels -join '')</Relationships>"

$styles = @"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
  <w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/><w:rPr><w:sz w:val="22"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Title"><w:name w:val="Title"/><w:rPr><w:b/><w:sz w:val="38"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:rPr><w:b/><w:sz w:val="30"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="ListParagraph"><w:name w:val="List Paragraph"/><w:basedOn w:val="Normal"/><w:pPr><w:ind w:left="720"/></w:pPr></w:style>
  <w:style w:type="paragraph" w:styleId="Caption"><w:name w:val="Caption"/><w:basedOn w:val="Normal"/><w:rPr><w:i/><w:sz w:val="20"/></w:rPr></w:style>
</w:styles>
"@

$numbering = @"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:numbering xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
  <w:abstractNum w:abstractNumId="0"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="bullet"/><w:lvlText w:val="•"/><w:lvlJc w:val="left"/><w:pPr><w:ind w:left="720" w:hanging="360"/></w:pPr></w:lvl></w:abstractNum>
  <w:num w:numId="1"><w:abstractNumId w:val="0"/></w:num>
</w:numbering>
"@

$document = "<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><w:document xmlns:w=`"http://schemas.openxmlformats.org/wordprocessingml/2006/main`" xmlns:r=`"http://schemas.openxmlformats.org/officeDocument/2006/relationships`"><w:body>$($script:body -join '')<w:sectPr><w:pgSz w:w=`"11906`" w:h=`"16838`"/><w:pgMar w:top=`"1134`" w:right=`"1134`" w:bottom=`"1134`" w:left=`"1134`"/></w:sectPr></w:body></w:document>"

New-Item -ItemType Directory -Path (Join-Path $tmpDir "_rels") | Out-Null
New-Item -ItemType Directory -Path (Join-Path $tmpDir "word") | Out-Null
New-Item -ItemType Directory -Path (Join-Path $tmpDir "word\_rels") | Out-Null
New-Item -ItemType Directory -Path (Join-Path $tmpDir "word\media") | Out-Null

Write-Utf8File (Join-Path $tmpDir "[Content_Types].xml") $contentTypes
Write-Utf8File (Join-Path $tmpDir "_rels\.rels") $relsRoot
Write-Utf8File (Join-Path $tmpDir "word\document.xml") $document
Write-Utf8File (Join-Path $tmpDir "word\styles.xml") $styles
Write-Utf8File (Join-Path $tmpDir "word\numbering.xml") $numbering
Write-Utf8File (Join-Path $tmpDir "word\_rels\document.xml.rels") $docRels

foreach ($img in $images) {
  Copy-Item $img (Join-Path $tmpDir ("word\media\" + (Split-Path -Leaf $img)))
}

$zip = [System.IO.Compression.ZipFile]::Open($docxPath, [System.IO.Compression.ZipArchiveMode]::Create)
try {
  $files = Get-ChildItem $tmpDir -Recurse -File
  foreach ($file in $files) {
    $relative = $file.FullName.Substring($tmpDir.Length).TrimStart('\', '/')
    $entryName = $relative.Replace('\', '/')
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file.FullName, $entryName) | Out-Null
  }
} finally {
  $zip.Dispose()
}
Start-Sleep -Milliseconds 300
try {
  Remove-Item $tmpDir -Recurse -Force
} catch {
  Start-Sleep -Seconds 1
  Remove-Item $tmpDir -Recurse -Force
}

Write-Host "DOCX=$docxPath"
Write-Host "ASSETS=$assetDir"
