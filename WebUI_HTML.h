#ifndef WEBUI_HTML_H
#define WEBUI_HTML_H

#include <Arduino.h>

const char HTML_CHUNK_15[] PROGMEM = R"=====(";
        
        function updateOTAUptime() {
            const now = new Date();
            const uptimeElem = document.getElementById('otaUptime');
            if (uptimeElem) {
                uptimeElem.textContent = now.toLocaleTimeString('es-ES', {
                    hour12: false,
                    hour: '2-digit',
                    minute: '2-digit',
                    second: '2-digit'
                });
            }
        }
        
        function verifyAccess() {
            const password = document.getElementById('otaPassword').value;
            const messageElem = document.getElementById('accessMessage');
            
            if (password === OTA_PASSWORD) {
                accessGranted = true;
                messageElem.textContent = '✅ Acceso concedido';
                messageElem.className = 'status success';
                messageElem.style.display = 'block';
                
                document.getElementById('accessSection').style.display = 'none';
                document.getElementById('adminSection').style.display = 'block';
                
                setInterval(updateOTAUptime, 1000);
                
            } else {
                messageElem.textContent = '❌ Contraseña incorrecta';
                messageElem.className = 'status error';
                messageElem.style.display = 'block';
                
                setTimeout(() => {
                    document.getElementById('otaPassword').value = '';
                    messageElem.style.display = 'none';
                }, 2000);
            }
        }
        
        function handleFileSelect() {
            const fileInput = document.getElementById('firmwareFile');
            const file = fileInput.files[0];
            const messageElem = document.getElementById('fileMessage');
            const updateButton = document.getElementById('updateButton');
            
            if (file) {
                if (!file.name.endsWith('.bin')) {
                    messageElem.textContent = '❌ Solo se permiten archivos .bin';
                    messageElem.className = 'status error';
                    messageElem.style.display = 'block';
                    updateButton.style.display = 'none';
                    return;
                }
                
                const fileSizeMB = (file.size / (1024 * 1024)).toFixed(2);
                
                if (file.size > 3700000) {
                    messageElem.textContent = '❌ Archivo demasiado grande (' + fileSizeMB + ' MB)';
                    messageElem.className = 'status error';
                    messageElem.style.display = 'block';
                    updateButton.style.display = 'none';
                    return;
                }
                
                messageElem.textContent = '✅ Archivo válido: ' + file.name + ' (' + fileSizeMB + ' MB)';
                messageElem.className = 'status success';
                messageElem.style.display = 'block';
                updateButton.style.display = 'block';
                
                selectedFirmwareFile = file;
                
            } else {
                messageElem.textContent = '❌ No se seleccionó ningún archivo';
                messageElem.className = 'status error';
                messageElem.style.display = 'block';
                updateButton.style.display = 'none';
            }
        }
        
        function startOTAUpdate() {
            if (!accessGranted || !selectedFirmwareFile) {
                alert('Acceso no autorizado o archivo no seleccionado');
                return;
            }
            
            const updateButton = document.getElementById('updateButton');
            const progressContainer = document.getElementById('progressContainer');
            const progressBar = document.getElementById('progressBar');
            const messageElem = document.getElementById('fileMessage');
            
            updateButton.disabled = true;
            updateButton.textContent = 'Subiendo...';
            progressContainer.style.display = 'block';
            
            const xhr = new XMLHttpRequest();
            
            xhr.upload.addEventListener('progress', function(event) {
                if (event.lengthComputable) {
                    const percentComplete = Math.round((event.loaded / event.total) * 100);
                    progressBar.style.width = percentComplete + '%';
                    progressBar.textContent = percentComplete + '%';
                    
                    messageElem.textContent = 'Subiendo: ' + percentComplete + '%';
                    messageElem.className = 'status info';
                    messageElem.style.display = 'block';
                }
            });
            
            xhr.addEventListener('load', function() {
                if (this.status === 200) {
                    progressBar.style.background = 'linear-gradient(90deg, #00C853 0%, #4CAF50 100%)';
                    progressBar.textContent = '✅ Completado!';
                    
                    messageElem.textContent = '✅ Actualización completada. Reiniciando...';
                    messageElem.className = 'status success';
                    
                    setTimeout(() => {
                        window.location.reload();
                    }, 3000);
                    
                } else {
                    progressBar.style.background = 'linear-gradient(90deg, #F44336 0%, #D32F2F 100%)';
                    progressBar.textContent = '❌ Error';
                    
                    messageElem.textContent = '❌ Error en la actualización (Código: ' + this.status + ')';
                    messageElem.className = 'status error';
                    
                    updateButton.disabled = false;
                    updateButton.textContent = 'Reintentar';
                }
            });
            
            xhr.addEventListener('error', function() {
                progressBar.style.background = 'linear-gradient(90deg, #F44336 0%, #D32F2F 100%)';
                progressBar.textContent = '❌ Error de conexión';
                
                messageElem.textContent = '❌ Error de conexión durante la actualización';
                messageElem.className = 'status error';
                
                updateButton.disabled = false;
                updateButton.textContent = 'Reintentar';
            });
            
            xhr.open('POST', '/ota/update', true);
            xhr.setRequestHeader('Content-Type', 'application/octet-stream');
            xhr.send(selectedFirmwareFile);
        }
        
        function saveStaticIP() {
            const ip = document.getElementById('staticIp').value.trim();
            const netmask = document.getElementById('staticNetmask').value.trim();
            const gateway = document.getElementById('staticGateway').value.trim();
            const dns = document.getElementById('staticDns').value.trim();
            
            const msgDiv = document.getElementById('ipMessage');
            
            // Si se quiere DHCP
            if (ip === "" || ip.toLowerCase() === "dhcp") {
                fetch('/ota/setstaticip', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ ip: "dhcp" })
                })
                .then(response => response.json())
                .then(data => {
                    msgDiv.textContent = data.message;
                    msgDiv.className = 'status ' + (data.status === 'success' ? 'success' : 'error');
                    msgDiv.style.display = 'block';
                    if (data.status === 'success') {
                        setTimeout(() => { location.reload(); }, 2000);
                    }
                })
                .catch(err => {
                    msgDiv.textContent = 'Error: ' + err;
                    msgDiv.className = 'status error';
                    msgDiv.style.display = 'block';
                });
                return;
            }
            
            // Validar campos
            if (!ip || !netmask || !gateway) {
                msgDiv.textContent = '❌ IP, máscara y gateway son obligatorios para IP fija';
                msgDiv.className = 'status error';
                msgDiv.style.display = 'block';
                return;
            }
            
            fetch('/ota/setstaticip', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ ip, netmask, gateway, dns })
            })
            .then(response => response.json())
            .then(data => {
                msgDiv.textContent = data.message;
                msgDiv.className = 'status ' + (data.status === 'success' ? 'success' : 'error');
                msgDiv.style.display = 'block';
                if (data.status === 'success') {
                    setTimeout(() => { location.reload(); }, 2000);
                }
            })
            .catch(err => {
                msgDiv.textContent = 'Error: ' + err;
                msgDiv.className = 'status error';
                msgDiv.style.display = 'block';
            });
        }
        
        function resetToDHCP() {
            document.getElementById('staticIp').value = '';
            saveStaticIP();
        }
        
        function restartDevice() {
            if (confirm('¿Está seguro de que desea reiniciar el dispositivo?')) {
                const messageElem = document.getElementById('adminMessage');
                messageElem.textContent = 'Reiniciando dispositivo...';
                messageElem.className = 'status info';
                messageElem.style.display = 'block';
                
                fetch('/ota/restart')
                    .then(() => {
                        messageElem.textContent = '✅ Reinicio iniciado. El dispositivo se reiniciará en breve...';
                        messageElem.className = 'status success';
                        
                        setTimeout(() => {
                            window.location.reload();
                        }, 3000);
                    })
                    .catch(error => {
                        messageElem.textContent = '❌ Error: ' + error;
                        messageElem.className = 'status error';
                    });
            }
        }
        
        function factoryReset() {
            if (confirm('⚠️ ADVERTENCIA: Esta acción restaurará el dispositivo a su configuración de fábrica.\n\n¿Está completamente seguro?')) {
                const messageElem = document.getElementById('adminMessage');
                messageElem.textContent = 'Realizando reset de fábrica...';
                messageElem.className = 'status info';
                messageElem.style.display = 'block';
                
                fetch('/ota/resetfactory')
                    .then(() => {
                        messageElem.textContent = '✅ Reset de fábrica completado. El dispositivo se reiniciará...';
                        messageElem.className = 'status success';
                        
                        setTimeout(() => {
                            window.location.reload();
                    }, 3000);
                    })
                    .catch(error => {
                        messageElem.textContent = '❌ Error: ' + error;
                        messageElem.className = 'status error';
                    });
            }
        }
        
        document.addEventListener('DOMContentLoaded', function() {
            const fileUpload = document.querySelector('.file-upload');
            const fileInput = document.getElementById('firmwareFile');
            
            ['dragenter', 'dragover', 'dragleave', 'drop'].forEach(eventName => {
                fileUpload.addEventListener(eventName, preventDefaults, false);
            });
            
            function preventDefaults(e) {
                e.preventDefault();
                e.stopPropagation();
            }
            
            ['dragenter', 'dragover'].forEach(eventName => {
                fileUpload.addEventListener(eventName, highlight, false);
            });
            
            ['dragleave', 'drop'].forEach(eventName => {
                fileUpload.addEventListener(eventName, unhighlight, false);
            });
            
            function highlight() {
                fileUpload.style.background = 'rgba(64, 165, 224, 0.2)';
                fileUpload.style.borderColor = '#00C853';
            }
            
            function unhighlight() {
                fileUpload.style.background = '';
                fileUpload.style.borderColor = '#40a5e0';
            }
            
            fileUpload.addEventListener('drop', handleDrop, false);
            
            function handleDrop(e) {
                const dt = e.dataTransfer;
                const files = dt.files;
                
                if (files.length > 0) {
                    fileInput.files = files;
                    handleFileSelect();
                }
            }
        });
    </script>
</body>
</html>
        )=====";

const char HTML_CHUNK_14[] PROGMEM = R"=====(" placeholder="8.8.8.8">
                </div>
                <div style="display: flex; gap: 10px; margin-top: 20px;">
                    <button class="btn btn-warning" onclick="saveStaticIP()">💾 Guardar IP Estática</button>
                    <button class="btn" onclick="resetToDHCP()">🌐 Volver a DHCP</button>
                </div>
                <div id="ipMessage" class="status"></div>
            </div>
            
            <div class="section">
                <h2>⚙️ Administración del Sistema</h2>
                <p>Operaciones de mantenimiento y administración del dispositivo.</p>
                
                <div style="display: flex; flex-wrap: wrap; gap: 10px; margin-top: 20px;">
                    <button class="btn" onclick="restartDevice()">🔄 Reiniciar Dispositivo</button>
                    <button class="btn btn-danger" onclick="factoryReset()">🗑️ Reset de Fábrica</button>
                    <a href="/" class="btn">🏠 Volver al Panel Principal</a>
                    <a href="/voxconfig" class="btn">⚙️ Configurar Productos</a>
                    <a href="/ota" class="btn">🔄 Recargar Panel OTA</a>
                </div>
                
                <div id="adminMessage" class="status"></div>
            </div>
        </div>
    </div>
    
    <script>
        let accessGranted = false;
        let selectedFirmwareFile = null;
        const OTA_PASSWORD = ")=====";

const char HTML_CHUNK_13[] PROGMEM = R"=====(" placeholder="192.168.1.1">
                </div>
                <div class="ip-config">
                    <label>DNS:</label>
                    <input type="text" id="staticDns" value=")=====";

const char HTML_CHUNK_12[] PROGMEM = R"=====(" placeholder="255.255.255.0">
                </div>
                <div class="ip-config">
                    <label>Puerta de enlace:</label>
                    <input type="text" id="staticGateway" value=")=====";

const char HTML_CHUNK_11[] PROGMEM = R"=====(" placeholder="192.168.1.100">
                </div>
                <div class="ip-config">
                    <label>Máscara de subred:</label>
                    <input type="text" id="staticNetmask" value=")=====";

const char HTML_CHUNK_10[] PROGMEM = R"=====(</span></p>
            </div>
            
            <div class="section">
                <h2>🌐 Actualización de Firmware</h2>
                <p>Seleccione un archivo .bin para actualizar el firmware del dispositivo.</p>
                
                <div class="file-upload" onclick="document.getElementById('firmwareFile').click()">
                    <strong>📁 Seleccionar archivo .bin</strong><br>
                    <span style="font-size: 14px; color: #aaa;">Haga clic o arrastre el archivo aquí</span>
                </div>
                
                <input type="file" id="firmwareFile" accept=".bin" style="display: none;" onchange="handleFileSelect()">
                
                <div id="fileInfo" style="text-align: center; color: #aaa; font-size: 14px;">
                    Tamaño máximo: 3.7MB | Solo archivos .bin
                </div>
                
                <div id="fileMessage" class="status"></div>
                
                <button class="btn btn-success" id="updateButton" style="display: none; width: 100%;" onclick="startOTAUpdate()">
                    🚀 Iniciar Actualización
                </button>
                
                <div class="progress-container" id="progressContainer">
                    <div class="progress-bar" id="progressBar">0%</div>
                </div>
            </div>
            
            <div class="section">
                <h2>⚙️ Configuración IP Estática</h2>
                <p>Configure una IP fija para el dispositivo. Deje los campos vacíos o ingrese "dhcp" para volver a DHCP.</p>
                
                <div class="ip-config">
                    <label>Dirección IP:</label>
                    <input type="text" id="staticIp" value=")=====";

const char HTML_CHUNK_9[] PROGMEM = R"=====( KB</p>
                <p><strong>Uptime:</strong> <span id="otaUptime">)=====";

const char HTML_CHUNK_8[] PROGMEM = R"=====( dBm)</p>
                <p><strong>Memoria Libre:</strong> )=====";

const char HTML_CHUNK_7[] PROGMEM = R"=====(</p>
                <p><strong>Calidad WiFi:</strong> )=====";

const char HTML_CHUNK_6[] PROGMEM = R"=====(</p>
                <p><strong>MAC Address:</strong> )=====";

const char HTML_CHUNK_5[] PROGMEM = R"=====(</p>
                <p><strong>IP del Dispositivo:</strong> )=====";

const char HTML_CHUNK_4[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Panel de actualización - WFT-02</title>
    <style>
:root {
  --bg-dark: #0b1120;
  --bg-card: #0f172a;
  --border-color: #1e293b;
  --text-main: #f8fafc;
  --text-muted: #94a3b8;
  --accent-blue: #38bdf8;
  --glow-white: rgba(255, 255, 255, 0.4);
  --success: #10b981;
  --warning: #f59e0b;
  --danger: #ef4444;
}

* { box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif; }
body { background: var(--bg-dark); color: var(--text-main); padding: 15px; }
.container { max-width: 900px; margin: 0 auto; }

.header {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 15px;
  margin-bottom: 25px; padding: 15px 20px;
  background: var(--bg-card); border-radius: 12px;
  border: 1px solid var(--border-color);
}
.header h1 { font-size: 22px; font-weight: 800; letter-spacing: 1px; margin:0; }
.header p { color: var(--text-muted); font-size: 14px; margin-top: 5px; }

.badges { display: flex; gap: 10px; flex-wrap: wrap; }
.badge {
  background: #000; padding: 6px 14px; border-radius: 20px;
  font-size: 12px; font-weight: 600; border: 1px solid var(--border-color);
  display: flex; align-items: center; gap: 8px; color: var(--text-muted);
}
.dot { width: 8px; height: 8px; border-radius: 50%; }
.dot.green { background: var(--success); box-shadow: 0 0 8px var(--success); }
.dot.orange { background: var(--warning); box-shadow: 0 0 8px var(--warning); }
.dot.red { background: var(--danger); box-shadow: 0 0 8px var(--danger); }

.card {
  background: var(--bg-card); border: 1px solid var(--border-color);
  border-radius: 12px; padding: 20px; margin-bottom: 20px;
}
.card-title {
  color: var(--accent-blue); font-size: 16px; font-weight: 700;
  margin-bottom: 20px; padding-bottom: 10px; border-bottom: 1px solid var(--border-color);
}

.price-line {
  display: flex; justify-content: space-between; align-items: center;
  padding: 15px 10px; border-bottom: 1px solid var(--border-color);
}
.price-line:last-child { border-bottom: none; }
.price-label { color: var(--text-muted); font-size: 14px; font-weight: 700; letter-spacing: 0.5px; text-transform: uppercase; }
.price-value {
  font-family: 'Courier New', Consolas, monospace;
  font-size: 36px; color: #ffffff;
  text-shadow: 0 0 10px var(--glow-white), 0 0 20px var(--glow-white);
  min-width: 140px; text-align: right; font-style: italic;
}

.stats-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(140px, 1fr)); gap: 15px; }
.stat-box {
  background: #000; border: 1px solid var(--border-color);
  border-radius: 8px; padding: 15px; text-align: center;
}
.stat-value-box { font-size: 22px; font-weight: 800; margin-bottom: 5px; color: var(--text-main); }
.stat-label-box { font-size: 11px; color: var(--text-muted); text-transform: uppercase; letter-spacing: 1px; }

.stats-grid.stats-grid-devices {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-telemetry {
  display: grid;
  grid-template-columns: repeat(5, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-devices .stat-box,
.stats-grid.stats-grid-telemetry .stat-box {
  min-width: 0;
  padding: 10px 6px;
}
.stats-grid.stats-grid-devices .stat-value-box,
.stats-grid.stats-grid-telemetry .stat-value-box {
  font-size: clamp(10px, 1.35vw, 14px);
  font-weight: 800;
  margin-bottom: 4px;
  word-break: break-all;
  line-height: 1.15;
}
.stats-grid.stats-grid-devices .stat-label-box,
.stats-grid.stats-grid-telemetry .stat-label-box {
  font-size: 8px;
  letter-spacing: 0.35px;
}

.btn {
  background: transparent; border: 1px solid var(--border-color);
  color: var(--text-muted); padding: 10px 20px; border-radius: 8px;
  cursor: pointer; font-size: 14px; font-weight: 600; text-decoration: none;
  transition: all 0.2s; display: inline-block; text-align: center;
}
.btn:hover { background: var(--border-color); color: white; border-color: var(--text-muted); }
.btn-group { display: flex; gap: 10px; flex-wrap: wrap; margin-top: 20px; }

.btn-toolbar-row {
  display: flex;
  flex-wrap: nowrap;
  justify-content: center;
  align-items: stretch;
  gap: 5px;
  margin-top: 20px;
  width: 100%;
}
.btn-toolbar-row .btn {
  flex: 1 1 0;
  min-width: 0;
  font-size: clamp(9px, 1.65vw, 12px);
  font-weight: 600;
  padding: 8px 4px;
  line-height: 1.2;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

table { width: 100%; border-collapse: collapse; margin: 15px 0; }
th, td { padding: 12px 10px; text-align: left; border-bottom: 1px solid var(--border-color); font-size: 14px; }
th { color: var(--accent-blue); font-weight: 600; text-transform: uppercase; font-size: 12px; }
select, input[type='text'], input[type='password'] {
  padding: 10px; background: #000; border: 1px solid var(--border-color);
  color: white; border-radius: 6px; box-sizing: border-box; font-family: 'Inter', sans-serif;
}
select:focus, input:focus { border-color: var(--accent-blue); outline: none; }
.form-group { margin-bottom: 15px; }
.form-group label { display: block; color: var(--text-muted); margin-bottom: 8px; font-size: 14px; }
.form-group input { width: 100%; }

.status { padding: 12px; border-radius: 6px; margin: 15px 0; font-weight: 600; text-align: center; display: none; }
.success { background: rgba(16, 185, 129, 0.2); color: var(--success); border: 1px solid var(--success); }
.error { background: rgba(239, 68, 68, 0.2); color: var(--danger); border: 1px solid var(--danger); }
.info { background: rgba(56, 189, 248, 0.2); color: var(--accent-blue); border: 1px solid var(--accent-blue); }

.file-upload {
  padding: 30px; border: 2px dashed var(--border-color); border-radius: 8px;
  text-align: center; cursor: pointer; color: var(--text-muted); transition: all 0.2s;
}
.file-upload:hover { border-color: var(--accent-blue); color: var(--accent-blue); }

@media (max-width: 600px) {
  .header { flex-direction: column; align-items: flex-start; }
  .price-label { font-size: 12px; }
  .price-value { font-size: 28px; }
  .btn { width: 100%; }
  .btn-toolbar-row { flex-wrap: nowrap; }
  .btn-toolbar-row .btn {
    width: auto !important;
    flex: 1 1 0;
    min-width: 0;
    font-size: clamp(8px, 2.4vw, 11px);
    padding: 8px 3px;
  }
}
</style>

</head>
<body>
    <div class="container">
        <div class="header">
            <div>
                <h1>Panel de actualización WFT-02</h1>
                <p>Acceso Administrativo Protegido</p>
            </div>
        </div>
        
        <div class="card" id="accessSection">
            <div class="card-title">Verificación de Acceso</div>
            <p style="color: var(--text-muted); margin-bottom: 15px;">Ingrese la contraseña de administración para acceder al panel OTA.</p>
            
            <div class="form-group">
                <input type="password" id="otaPassword" placeholder="Contraseña OTA">
            </div>
            <button class="btn" onclick="verifyAccess()" style="background: var(--accent-blue); color: #000;">Verificar Acceso</button>
            <div id="accessMessage" class="status"></div>
        </div>
        
        <div id="adminSection" style="display: none;">
            <div class="card">
                <div class="card-title">Telemetría del Sistema</div>
                <div class="stats-grid" style="margin-bottom: 15px;">
                    <div class="stat-box">
                        <div class="stat-value-box">V
)=====";

const char HTML_CHUNK_3[] PROGMEM = R"=====(

        <div style='margin-top: 40px; text-align: center; border-top: 1px solid var(--border-color); padding-top: 20px;'>
            <p style='color: var(--text-muted); font-size: 12px; line-height: 1.6;'>
                <strong>Acerca de esta interface</strong><br>
                Este interface está desarrollada para WFT-02 por 
                <a href='http://sys-srl.com.ar/' target='_blank' style='color: var(--accent-blue); text-decoration: none;'>Sistemas y Servicios SRL</a>, 
                empresa de larga trayectoria en brindar soluciones para estaciones de servicios.<br><br>
                Registre el cartel y vea precios e historial en:<br>
                <a href='https://carteldigital.sys-srl.com.ar' target='_blank' style='color: var(--accent-blue); text-decoration: none; font-weight: bold;'>carteldigital.sys-srl.com.ar</a>
            </p>
        </div>
    </div>

    <script>
        function consultarPrecios() {
            const statusDiv = document.getElementById('statusMessage');
            if (statusDiv) {
                statusDiv.textContent = 'Consultando...';
                statusDiv.className = 'status info';
                statusDiv.style.display = 'block';
            }
            fetch('/consultar', { method: 'POST' })
                .then(response => response.json())
                .then(data => {
                    if (data.status === 'success') {
                        if (statusDiv) {
                            statusDiv.textContent = '✅ Consulta exitosa';
                            statusDiv.className = 'status success';
                        }
                        const tramaElem = document.getElementById('tramaDebug');
                        if (tramaElem && data.trama) {
                            // Show in GREEN
                            tramaElem.style.color = '#10b981';
                            tramaElem.textContent = 'Trama: ' + data.trama;
                            // Wait 3 seconds, then revert to subtle
                            setTimeout(() => {
                                tramaElem.style.color = '#334155';
                                tramaElem.textContent = 'Debug Trama: ' + data.trama;
                            }, 3000);
                        }
                    } else {
                        if (statusDiv) {
                            statusDiv.textContent = '❌ Error en consulta';
                            statusDiv.className = 'status error';
                        }
                    }
                    setTimeout(() => { if (statusDiv) statusDiv.style.display = 'none'; }, 3000);
                })
                .catch(error => {
                    if (statusDiv) {
                        statusDiv.textContent = '❌ Error de conexión';
                        statusDiv.className = 'status error';
                        setTimeout(() => statusDiv.style.display = 'none', 3000);
                    }
                });
        }
        function testComunicacion() {
            const statusDiv = document.getElementById('statusMessage');
            if (statusDiv) {
                statusDiv.textContent = 'Probando comunicación...';
                statusDiv.className = 'status info';
                statusDiv.style.display = 'block';
            }
            fetch('/test')
                .then(response => response.json())
                .then(data => {
                    if (data.status === 'respuesta_recibida') {
                        statusDiv.textContent = '✅ RS-485 OK';
                        statusDiv.className = 'status success';
                    } else {
                        statusDiv.textContent = '❌ Sin respuesta';
                        statusDiv.className = 'status error';
                    }
                    setTimeout(() => statusDiv.style.display = 'none', 3000);
                })
                .catch(error => {
                    if (statusDiv) {
                        statusDiv.textContent = '❌ Error de conexión';
                        statusDiv.className = 'status error';
                        setTimeout(() => statusDiv.style.display = 'none', 3000);
                    }
                });
        }
        setInterval(function() { window.location.reload(); }, 10000);
    </script>
</body>
</html>

)=====";

const char HTML_CHUNK_2[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0">
    <title>Interface WFT-02</title>
    <style>
:root {
  --bg-dark: #0b1120;
  --bg-card: #0f172a;
  --border-color: #1e293b;
  --text-main: #f8fafc;
  --text-muted: #94a3b8;
  --accent-blue: #38bdf8;
  --glow-white: rgba(255, 255, 255, 0.4);
  --success: #10b981;
  --warning: #f59e0b;
  --danger: #ef4444;
}

* { box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif; }
body { background: var(--bg-dark); color: var(--text-main); padding: 15px; }
.container { max-width: 900px; margin: 0 auto; }

.header {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 15px;
  margin-bottom: 25px; padding: 15px 20px;
  background: var(--bg-card); border-radius: 12px;
  border: 1px solid var(--border-color);
}
.header h1 { font-size: 22px; font-weight: 800; letter-spacing: 1px; margin:0; }
.header p { color: var(--text-muted); font-size: 14px; margin-top: 5px; }

.badges { display: flex; gap: 10px; flex-wrap: wrap; }
.badge {
  background: #000; padding: 6px 14px; border-radius: 20px;
  font-size: 12px; font-weight: 600; border: 1px solid var(--border-color);
  display: flex; align-items: center; gap: 8px; color: var(--text-muted);
}
.dot { width: 8px; height: 8px; border-radius: 50%; }
.dot.green { background: var(--success); box-shadow: 0 0 8px var(--success); }
.dot.orange { background: var(--warning); box-shadow: 0 0 8px var(--warning); }
.dot.red { background: var(--danger); box-shadow: 0 0 8px var(--danger); }

.card {
  background: var(--bg-card); border: 1px solid var(--border-color);
  border-radius: 12px; padding: 20px; margin-bottom: 20px;
}
.card-title {
  color: var(--accent-blue); font-size: 16px; font-weight: 700;
  margin-bottom: 20px; padding-bottom: 10px; border-bottom: 1px solid var(--border-color);
}

.price-line {
  display: flex; justify-content: space-between; align-items: center;
  padding: 15px 10px; border-bottom: 1px solid var(--border-color);
}
.price-line:last-child { border-bottom: none; }
.price-label { color: var(--text-muted); font-size: 14px; font-weight: 700; letter-spacing: 0.5px; text-transform: uppercase; }
.price-value {
  font-family: 'Courier New', Consolas, monospace;
  font-size: 36px; color: #ffffff;
  text-shadow: 0 0 10px var(--glow-white), 0 0 20px var(--glow-white);
  min-width: 140px; text-align: right; font-style: italic;
}

.stats-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(140px, 1fr)); gap: 15px; }
.stat-box {
  background: #000; border: 1px solid var(--border-color);
  border-radius: 8px; padding: 15px; text-align: center;
}
.stat-value-box { font-size: 22px; font-weight: 800; margin-bottom: 5px; color: var(--text-main); }
.stat-label-box { font-size: 11px; color: var(--text-muted); text-transform: uppercase; letter-spacing: 1px; }

.stats-grid.stats-grid-devices {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-telemetry {
  display: grid;
  grid-template-columns: repeat(5, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-devices .stat-box,
.stats-grid.stats-grid-telemetry .stat-box {
  min-width: 0;
  padding: 10px 6px;
}
.stats-grid.stats-grid-devices .stat-value-box,
.stats-grid.stats-grid-telemetry .stat-value-box {
  font-size: clamp(10px, 1.35vw, 14px);
  font-weight: 800;
  margin-bottom: 4px;
  word-break: break-all;
  line-height: 1.15;
}
.stats-grid.stats-grid-devices .stat-label-box,
.stats-grid.stats-grid-telemetry .stat-label-box {
  font-size: 8px;
  letter-spacing: 0.35px;
}

.btn {
  background: transparent; border: 1px solid var(--border-color);
  color: var(--text-muted); padding: 10px 20px; border-radius: 8px;
  cursor: pointer; font-size: 14px; font-weight: 600; text-decoration: none;
  transition: all 0.2s; display: inline-block; text-align: center;
}
.btn:hover { background: var(--border-color); color: white; border-color: var(--text-muted); }
.btn-group { display: flex; gap: 10px; flex-wrap: wrap; margin-top: 20px; }

.btn-toolbar-row {
  display: flex;
  flex-wrap: nowrap;
  justify-content: center;
  align-items: stretch;
  gap: 5px;
  margin-top: 20px;
  width: 100%;
}
.btn-toolbar-row .btn {
  flex: 1 1 0;
  min-width: 0;
  font-size: clamp(9px, 1.65vw, 12px);
  font-weight: 600;
  padding: 8px 4px;
  line-height: 1.2;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

table { width: 100%; border-collapse: collapse; margin: 15px 0; }
th, td { padding: 12px 10px; text-align: left; border-bottom: 1px solid var(--border-color); font-size: 14px; }
th { color: var(--accent-blue); font-weight: 600; text-transform: uppercase; font-size: 12px; }
select, input[type='text'], input[type='password'] {
  padding: 10px; background: #000; border: 1px solid var(--border-color);
  color: white; border-radius: 6px; box-sizing: border-box; font-family: 'Inter', sans-serif;
}
select:focus, input:focus { border-color: var(--accent-blue); outline: none; }
.form-group { margin-bottom: 15px; }
.form-group label { display: block; color: var(--text-muted); margin-bottom: 8px; font-size: 14px; }
.form-group input { width: 100%; }

.status { padding: 12px; border-radius: 6px; margin: 15px 0; font-weight: 600; text-align: center; display: none; }
.success { background: rgba(16, 185, 129, 0.2); color: var(--success); border: 1px solid var(--success); }
.error { background: rgba(239, 68, 68, 0.2); color: var(--danger); border: 1px solid var(--danger); }
.info { background: rgba(56, 189, 248, 0.2); color: var(--accent-blue); border: 1px solid var(--accent-blue); }

.file-upload {
  padding: 30px; border: 2px dashed var(--border-color); border-radius: 8px;
  text-align: center; cursor: pointer; color: var(--text-muted); transition: all 0.2s;
}
.file-upload:hover { border-color: var(--accent-blue); color: var(--accent-blue); }

@media (max-width: 600px) {
  .header { flex-direction: column; align-items: flex-start; }
  .price-label { font-size: 12px; }
  .price-value { font-size: 28px; }
  .btn { width: 100%; }
  .btn-toolbar-row { flex-wrap: nowrap; }
  .btn-toolbar-row .btn {
    width: auto !important;
    flex: 1 1 0;
    min-width: 0;
    font-size: clamp(8px, 2.4vw, 11px);
    padding: 8px 3px;
  }
}
</style>

</head>
<body>
    <div class="container">

)=====";

const char HTML_CHUNK_1[] PROGMEM = R"=====(

            </table>
            </div>
            <div class='btn-group' style='margin-top: 20px; text-align: center; justify-content: center;'>
                <button type='submit' class='btn' style='background: var(--success); color: #fff;'>Guardar Configuración</button>
                <a href='/voxconfig' class='btn'>Recargar</a>
                <a href='/' class='btn'>Volver al Panel Principal</a>
            </div>
            </form>
        </div>
    </div>

    <script>
        function consultarPrecios() {
            const statusDiv = document.getElementById('statusMessage');
            if (statusDiv) {
                statusDiv.textContent = 'Consultando...';
                statusDiv.className = 'status info';
                statusDiv.style.display = 'block';
            }
            fetch('/consultar', { method: 'POST' })
                .then(response => response.json())
                .then(data => {
                    if (data.status === 'success') {
                        if (statusDiv) {
                            statusDiv.textContent = '✅ Consulta exitosa';
                            statusDiv.className = 'status success';
                        }
                        const tramaElem = document.getElementById('tramaDebug');
                        if (tramaElem && data.trama) {
                            // Show in GREEN
                            tramaElem.style.color = '#10b981';
                            tramaElem.textContent = 'Trama: ' + data.trama;
                            // Wait 3 seconds, then revert to subtle
                            setTimeout(() => {
                                tramaElem.style.color = '#334155';
                                tramaElem.textContent = 'Debug Trama: ' + data.trama;
                            }, 3000);
                        }
                    } else {
                        if (statusDiv) {
                            statusDiv.textContent = '❌ Error en consulta';
                            statusDiv.className = 'status error';
                        }
                    }
                    setTimeout(() => { if (statusDiv) statusDiv.style.display = 'none'; }, 3000);
                })
                .catch(error => {
                    if (statusDiv) {
                        statusDiv.textContent = '❌ Error de conexión';
                        statusDiv.className = 'status error';
                        setTimeout(() => statusDiv.style.display = 'none', 3000);
                    }
                });
        }
        function testComunicacion() {
            const statusDiv = document.getElementById('statusMessage');
            if (statusDiv) {
                statusDiv.textContent = 'Probando comunicación...';
                statusDiv.className = 'status info';
                statusDiv.style.display = 'block';
            }
            fetch('/test')
                .then(response => response.json())
                .then(data => {
                    if (data.status === 'respuesta_recibida') {
                        statusDiv.textContent = '✅ RS-485 OK';
                        statusDiv.className = 'status success';
                    } else {
                        statusDiv.textContent = '❌ Sin respuesta';
                        statusDiv.className = 'status error';
                    }
                    setTimeout(() => statusDiv.style.display = 'none', 3000);
                })
                .catch(error => {
                    if (statusDiv) {
                        statusDiv.textContent = '❌ Error de conexión';
                        statusDiv.className = 'status error';
                        setTimeout(() => statusDiv.style.display = 'none', 3000);
                    }
                });
        }
        // Auto-refresh opcional cada 30 segundos, si quieres.
        // setInterval(() => { window.location.reload(); }, 30000);
    </script>
</body>
</html>

)=====";

const char HTML_CHUNK_0[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang='es'>
<head>
    <meta charset='UTF-8'>
    <meta name='viewport' content='width=device-width, initial-scale=1.0'>
    <title>Configuración de Productos - WFT-02</title>
    <style>
:root {
  --bg-dark: #0b1120;
  --bg-card: #0f172a;
  --border-color: #1e293b;
  --text-main: #f8fafc;
  --text-muted: #94a3b8;
  --accent-blue: #38bdf8;
  --glow-white: rgba(255, 255, 255, 0.4);
  --success: #10b981;
  --warning: #f59e0b;
  --danger: #ef4444;
}

* { box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif; }
body { background: var(--bg-dark); color: var(--text-main); padding: 15px; }
.container { max-width: 900px; margin: 0 auto; }

.header {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 15px;
  margin-bottom: 25px; padding: 15px 20px;
  background: var(--bg-card); border-radius: 12px;
  border: 1px solid var(--border-color);
}
.header h1 { font-size: 22px; font-weight: 800; letter-spacing: 1px; margin:0; }
.header p { color: var(--text-muted); font-size: 14px; margin-top: 5px; }

.badges { display: flex; gap: 10px; flex-wrap: wrap; }
.badge {
  background: #000; padding: 6px 14px; border-radius: 20px;
  font-size: 12px; font-weight: 600; border: 1px solid var(--border-color);
  display: flex; align-items: center; gap: 8px; color: var(--text-muted);
}
.dot { width: 8px; height: 8px; border-radius: 50%; }
.dot.green { background: var(--success); box-shadow: 0 0 8px var(--success); }
.dot.orange { background: var(--warning); box-shadow: 0 0 8px var(--warning); }
.dot.red { background: var(--danger); box-shadow: 0 0 8px var(--danger); }

.card {
  background: var(--bg-card); border: 1px solid var(--border-color);
  border-radius: 12px; padding: 20px; margin-bottom: 20px;
}
.card-title {
  color: var(--accent-blue); font-size: 16px; font-weight: 700;
  margin-bottom: 20px; padding-bottom: 10px; border-bottom: 1px solid var(--border-color);
}

.price-line {
  display: flex; justify-content: space-between; align-items: center;
  padding: 15px 10px; border-bottom: 1px solid var(--border-color);
}
.price-line:last-child { border-bottom: none; }
.price-label { color: var(--text-muted); font-size: 14px; font-weight: 700; letter-spacing: 0.5px; text-transform: uppercase; }
.price-value {
  font-family: 'Courier New', Consolas, monospace;
  font-size: 36px; color: #ffffff;
  text-shadow: 0 0 10px var(--glow-white), 0 0 20px var(--glow-white);
  min-width: 140px; text-align: right; font-style: italic;
}

.stats-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(140px, 1fr)); gap: 15px; }
.stat-box {
  background: #000; border: 1px solid var(--border-color);
  border-radius: 8px; padding: 15px; text-align: center;
}
.stat-value-box { font-size: 22px; font-weight: 800; margin-bottom: 5px; color: var(--text-main); }
.stat-label-box { font-size: 11px; color: var(--text-muted); text-transform: uppercase; letter-spacing: 1px; }

.stats-grid.stats-grid-devices {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-telemetry {
  display: grid;
  grid-template-columns: repeat(5, minmax(0, 1fr));
  gap: 8px;
}
.stats-grid.stats-grid-devices .stat-box,
.stats-grid.stats-grid-telemetry .stat-box {
  min-width: 0;
  padding: 10px 6px;
}
.stats-grid.stats-grid-devices .stat-value-box,
.stats-grid.stats-grid-telemetry .stat-value-box {
  font-size: clamp(10px, 1.35vw, 14px);
  font-weight: 800;
  margin-bottom: 4px;
  word-break: break-all;
  line-height: 1.15;
}
.stats-grid.stats-grid-devices .stat-label-box,
.stats-grid.stats-grid-telemetry .stat-label-box {
  font-size: 8px;
  letter-spacing: 0.35px;
}

.btn {
  background: transparent; border: 1px solid var(--border-color);
  color: var(--text-muted); padding: 10px 20px; border-radius: 8px;
  cursor: pointer; font-size: 14px; font-weight: 600; text-decoration: none;
  transition: all 0.2s; display: inline-block; text-align: center;
}
.btn:hover { background: var(--border-color); color: white; border-color: var(--text-muted); }
.btn-group { display: flex; gap: 10px; flex-wrap: wrap; margin-top: 20px; }

.btn-toolbar-row {
  display: flex;
  flex-wrap: nowrap;
  justify-content: center;
  align-items: stretch;
  gap: 5px;
  margin-top: 20px;
  width: 100%;
}
.btn-toolbar-row .btn {
  flex: 1 1 0;
  min-width: 0;
  font-size: clamp(9px, 1.65vw, 12px);
  font-weight: 600;
  padding: 8px 4px;
  line-height: 1.2;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

table { width: 100%; border-collapse: collapse; margin: 15px 0; }
th, td { padding: 12px 10px; text-align: left; border-bottom: 1px solid var(--border-color); font-size: 14px; }
th { color: var(--accent-blue); font-weight: 600; text-transform: uppercase; font-size: 12px; }
table th:first-child,
table td.line-label-cell {
  white-space: nowrap;
  min-width: 7rem;
  vertical-align: middle;
}
select, input[type='text'], input[type='password'] {
  padding: 10px; background: #000; border: 1px solid var(--border-color);
  color: white; border-radius: 6px; box-sizing: border-box; font-family: 'Inter', sans-serif;
}
select:focus, input:focus { border-color: var(--accent-blue); outline: none; }
.form-group { margin-bottom: 15px; }
.form-group label { display: block; color: var(--text-muted); margin-bottom: 8px; font-size: 14px; }
.form-group input { width: 100%; }

.status { padding: 12px; border-radius: 6px; margin: 15px 0; font-weight: 600; text-align: center; display: none; }
.success { background: rgba(16, 185, 129, 0.2); color: var(--success); border: 1px solid var(--success); }
.error { background: rgba(239, 68, 68, 0.2); color: var(--danger); border: 1px solid var(--danger); }
.info { background: rgba(56, 189, 248, 0.2); color: var(--accent-blue); border: 1px solid var(--accent-blue); }

.file-upload {
  padding: 30px; border: 2px dashed var(--border-color); border-radius: 8px;
  text-align: center; cursor: pointer; color: var(--text-muted); transition: all 0.2s;
}
.file-upload:hover { border-color: var(--accent-blue); color: var(--accent-blue); }

@media (max-width: 600px) {
  .header { flex-direction: column; align-items: flex-start; }
  .price-label { font-size: 12px; }
  .price-value { font-size: 28px; }
  .btn { width: 100%; }
  .btn-toolbar-row { flex-wrap: nowrap; }
  .btn-toolbar-row .btn {
    width: auto !important;
    flex: 1 1 0;
    min-width: 0;
    font-size: clamp(8px, 2.4vw, 11px);
    padding: 8px 3px;
  }
}
</style>

    <script>
    function toggleManualPrice(row, isAuto) {
        var priceInput = document.getElementById('price_' + row);
        if (priceInput) priceInput.disabled = isAuto;
    }
    function validatePrice(input) {
        let val = input.value.trim();
        let milesCheck = document.getElementById('miles_' + input.id.split('_')[1]);
        if (milesCheck && milesCheck.checked) {
            let digits = val.replace(/\./g, '');
            if (digits.length == 4) val = digits.substring(0,1) + '.' + digits.substring(1);
            else val = digits;
        } else {
            val = val.replace(/,/g, '.');
            let parts = val.split('.');
            if (parts.length > 2) val = parts[0] + '.' + parts.slice(1).join('');
            if (parts.length === 2 && parts[1].length > 3) parts[1] = parts[1].substring(0,3);
            val = parts.length === 2 ? parts[0] + '.' + parts[1] : parts[0];
        }
        input.value = val;
    }
    function validateAllPrices() {
        for(let i=0;i<5;i++){
            let inp = document.getElementById('price_'+i);
            if(inp && !inp.disabled) validatePrice(inp);
        }
        return true;
    }
    </script>
</head>
<body>
    <div class='container'>
        <div class='header'>
            <div>
                <h1>Configuración de Líneas de Precios</h1>
                <p>Asignación y routing del cartel físico</p>
            </div>
        </div>
        
        <div class='card' style="margin-bottom: 20px;">
            <p style="color: var(--text-muted); font-size: 14px; line-height: 1.6;">
            <strong>Cartel Físico:</strong> Tiene 5 líneas de precios. <strong>Sistema VOX:</strong> Envía precios de hasta 9 productos.<br>
            <strong>Asignación:</strong> Selecciona qué producto VOX corresponde a cada línea.<br>
            <strong>Modo Manual:</strong> Si desactivas 'Auto', podrás ingresar un precio fijo que no se actualizará.<br>
            </p>
        </div>
        
        <div class='card'>
            <form method='POST' action='/voxconfig' onsubmit='return validateAllPrices()'>
            <div style="overflow-x: auto;">
            <table>
                <tr>
                    <th>Línea</th><th>Producto (Nombre)</th><th>Producto VOX</th><th>Auto</th><th>Precio Manual</th>
                </tr>
)=====";

#endif
