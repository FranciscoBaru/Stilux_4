#ifndef DEBUG_LOG_H
#define DEBUG_LOG_H

#include <Arduino.h>
#include <stdarg.h>

namespace DebugLog {
constexpr size_t MAX_LINES = 80;
static String lines[MAX_LINES];
static size_t nextLine = 0;
static bool wrapped = false;
static String partialLine = "";

inline void push(const String &msg) {
  lines[nextLine] = msg;
  nextLine = (nextLine + 1) % MAX_LINES;
  if (nextLine == 0) {
    wrapped = true;
  }
}

inline void appendChar(char c) {
  if (c == '\r') {
    if (partialLine.length() > 0) {
      push(partialLine);
      partialLine = "";
    }
    return;
  }
  if (c == '\n') {
    push(partialLine);
    partialLine = "";
    return;
  }
  if (partialLine.length() < 240) {
    partialLine += c;
  }
}

inline void printf(const char *fmt, ...) {
  char buf[192];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  push(String(buf));
}

inline String escapeHtml(const String &raw) {
  String out;
  out.reserve(raw.length() + 8);
  for (size_t i = 0; i < raw.length(); i++) {
    const char c = raw[i];
    if (c == '&') out += F("&amp;");
    else if (c == '<') out += F("&lt;");
    else if (c == '>') out += F("&gt;");
    else if (c == '"') out += F("&quot;");
    else out += c;
  }
  return out;
}

inline String toText() {
  String out;
  const size_t count = wrapped ? MAX_LINES : nextLine;
  const size_t start = wrapped ? nextLine : 0;
  for (size_t i = 0; i < count; i++) {
    const size_t idx = (start + i) % MAX_LINES;
    out += lines[idx];
    out += '\n';
  }
  if (partialLine.length() > 0) {
    out += partialLine + '\n';
  }
  return out;
}

inline String toHtml(const String &logUrl) {
  String out;
  out.reserve(4096);
  out += F("<!doctype html><html lang='es'><head><meta charset='utf-8'>");
  out += F("<meta name='viewport' content='width=device-width,initial-scale=1'>");
  out += F("<title>Debug WFT-02</title><style>");
  out += F("body{margin:0;background:#0f172a;color:#dbeafe;font-family:ui-monospace,Consolas,monospace}");
  out += F("main{max-width:1100px;margin:auto;padding:16px}.logbox{height:70vh;overflow-y:scroll;background:#020617;border:1px solid #334155;border-radius:10px;padding:14px;scrollbar-color:#60a5fa #020617;scrollbar-width:thin}");
  out += F("pre{white-space:pre-wrap;margin:0}a{color:#93c5fd}.bar{display:flex;gap:12px;align-items:center;flex-wrap:wrap}</style></head><body><main>");
  out += F("<h2>Debug WFT-02</h2><div class='bar'><span>Datos sensibles ocultos. Actualización en tiempo real.</span><a href='/'>Volver</a><span id='st'>conectando...</span></div><div id='box' class='logbox'><pre id='log'>");
  out += escapeHtml(toText());
  out += F("</pre></div><script>const url='");
  out += logUrl;
  out += F("';const log=document.getElementById('log'),box=document.getElementById('box'),st=document.getElementById('st');let autoStick=true,updating=false;box.addEventListener('scroll',()=>{autoStick=(box.scrollTop+box.clientHeight)>=(box.scrollHeight-24)});async function upd(){if(updating)return;updating=true;try{const r=await fetch(url,{cache:'no-store',credentials:'same-origin'});if(!r.ok)throw new Error(r.status);const t=await r.text();if(log.textContent!==t){log.textContent=t;if(autoStick)box.scrollTop=box.scrollHeight;}st.textContent='online';}catch(e){st.textContent='sin datos: '+e.message;}finally{updating=false;}}upd();setInterval(upd,250);</script></main></body></html>");
  return out;
}

class DebugSerialT : public Print {
public:
  void begin(unsigned long baud) { Serial0.begin(baud); }
  void flush() { Serial0.flush(); }
  int available() { return Serial0.available(); }
  int read() { return Serial0.read(); }
  int peek() { return Serial0.peek(); }

  size_t write(uint8_t c) override {
    appendChar((char)c);
    return Serial0.write(c);
  }

  size_t write(const uint8_t *buffer, size_t size) override {
    for (size_t i = 0; i < size; i++) {
      appendChar((char)buffer[i]);
    }
    return Serial0.write(buffer, size);
  }

  int printf(const char *format, ...) {
    char buf[256];
    va_list args;
    va_start(args, format);
    const int len = vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    print(buf);
    return len;
  }
};

static DebugSerialT serial;
} // namespace DebugLog

#ifdef Serial
#undef Serial
#endif
#define Serial DebugLog::serial

#endif
