#include "SlintBibleRemote.h"
#include "SlintMobileServer.h" // DetectLanIPv4

#include <httplib.h>
#include <nlohmann/json.hpp>
#include <slint.h>

#include <chrono>
#include <thread>
#include <future>
#include <memory>

namespace ProyecThor::SlintUI {

namespace {

// Página móvil. Partida en trozos < 16 KB (límite de literales en MSVC).
const char* const kPageParts[] = {
R"P1(<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#09090b"><meta name="apple-mobile-web-app-capable" content="yes">
<title>ProyecThor · Biblia</title>
<style>
:root{--bg:#09090b;--s1:#141417;--s2:#1c1c20;--b:#2a2a30;--t:#f4f4f5;--m:#a1a1aa;--acc:#e4e4e7;--live:#22c55e;--sel:#3b82f6;--red:#ef4444}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--t);font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{padding:0 0 calc(96px + env(safe-area-inset-bottom))}
header{position:sticky;top:0;z-index:5;display:flex;align-items:center;gap:10px;padding:calc(10px + env(safe-area-inset-top)) 14px 10px;background:rgba(9,9,11,.92);backdrop-filter:blur(10px);border-bottom:1px solid var(--b)}
header h1{font-size:17px;margin:0;flex:1;display:flex;align-items:center;gap:8px}
.dot{width:9px;height:9px;border-radius:50%;background:#52525b;flex:none}
.dot.on{background:var(--live);box-shadow:0 0 8px var(--live)}
select,input{font:inherit;font-size:16px;color:var(--t);background:var(--s2);border:1px solid var(--b);border-radius:12px;padding:11px 12px;outline:none;width:100%}
select{appearance:none;-webkit-appearance:none;background-image:linear-gradient(45deg,transparent 50%,var(--m) 50%),linear-gradient(135deg,var(--m) 50%,transparent 50%);background-position:calc(100% - 18px) 50%,calc(100% - 13px) 50%;background-size:5px 5px;background-repeat:no-repeat;padding-right:32px}
select:focus,input:focus{border-color:#71717a}
#ver{width:auto;max-width:46%;padding:8px 30px 8px 10px;font-size:14px}
main{padding:12px 14px;display:flex;flex-direction:column;gap:12px}
.card{background:var(--s1);border:1px solid var(--b);border-radius:16px;padding:14px}
.lbl{font-size:11px;font-weight:800;letter-spacing:.08em;color:var(--m);text-transform:uppercase;display:flex;align-items:center;gap:6px}
#live.on{border-color:rgba(34,197,94,.45)}
#liveRef{font-size:17px;font-weight:800;margin:8px 0 4px}
#liveText{font-size:15px;line-height:1.45;color:#d4d4d8;display:-webkit-box;-webkit-line-clamp:4;-webkit-box-orient:vertical;overflow:hidden}
#live.open #liveText{-webkit-line-clamp:unset}
.row{display:flex;gap:10px}
.row>*{flex:1;min-width:0}
button{font:inherit;font-size:15px;font-weight:700;color:var(--t);background:var(--s2);border:1px solid var(--b);border-radius:12px;padding:12px;cursor:pointer;touch-action:manipulation}
button:active{transform:scale(.97);filter:brightness(1.2)}
button.pri{background:var(--acc);color:#09090b;border-color:#fff}
button.red{background:#2a1212;color:#fca5a5;border-color:#7f1d1d}
button.sm{padding:8px 12px;font-size:13px;flex:none}
.srch{position:relative}
.srch form{display:flex;gap:8px}
.srch input{flex:1}
#res{display:none;margin-top:8px;border:1px solid var(--b);border-radius:12px;overflow:hidden;max-height:55vh;overflow-y:auto;background:var(--s2)}
#res.show{display:block}
.it{padding:12px 14px;border-bottom:1px solid var(--b);cursor:pointer}
.it:last-child{border-bottom:0}
.it:active{background:#26262c}
.it b{display:block;font-size:15px}
.it span{display:block;font-size:13px;color:var(--m);margin-top:3px;line-height:1.35}
.it mark{background:rgba(250,204,21,.25);color:#fde68a;border-radius:3px;padding:0 2px}
.it .k{float:right;font-size:11px;color:var(--m);font-weight:700}
.hint{font-size:12px;color:var(--m);padding:10px 14px}
#verses{display:flex;flex-direction:column;gap:6px;margin-top:12px}
.v{display:flex;gap:10px;align-items:flex-start;padding:11px 12px;border-radius:12px;background:var(--s2);border:1px solid transparent;cursor:pointer;font-size:15px;line-height:1.45}
.v:active{filter:brightness(1.25)}
.v .n{flex:none;min-width:26px;font-weight:800;color:var(--m);font-size:13px;padding-top:2px}
.v.act{border-color:var(--sel);background:rgba(59,130,246,.12)}
.v.act .n{color:#93c5fd}
.v.live{border-color:var(--live);background:rgba(34,197,94,.12)}
.v.live .n{color:#86efac}
.chapnav{display:flex;gap:8px;margin-top:10px}
.chapnav button{flex:1;padding:9px;font-size:13px}
details summary{list-style:none;cursor:pointer;display:flex;align-items:center;justify-content:space-between}
details summary::-webkit-details-marker{display:none}
details summary:after{content:"▾";color:var(--m);transition:transform .2s}
details[open] summary:after{transform:rotate(180deg)}
.bar{position:fixed;left:0;right:0;bottom:0;z-index:6;display:flex;gap:10px;padding:10px 14px calc(10px + env(safe-area-inset-bottom));background:rgba(9,9,11,.95);backdrop-filter:blur(10px);border-top:1px solid var(--b)}
.bar button{flex:1;padding:17px 8px;font-size:17px}
.bar button.mid{flex:.55;font-size:14px}
#pinBox{position:fixed;inset:0;z-index:20;background:rgba(0,0,0,.85);display:none;align-items:center;justify-content:center;padding:24px}
#pinBox.show{display:flex}
#pinBox .card{width:100%;max-width:340px;text-align:center;display:flex;flex-direction:column;gap:12px}
#pinBox input{text-align:center;font-size:22px;letter-spacing:.3em}
#toast{position:fixed;left:50%;bottom:calc(100px + env(safe-area-inset-bottom));transform:translateX(-50%);background:#27272a;color:var(--t);padding:10px 16px;border-radius:999px;font-size:14px;opacity:0;transition:opacity .2s;pointer-events:none;z-index:30;white-space:nowrap;max-width:90vw;overflow:hidden;text-overflow:ellipsis}
#toast.show{opacity:1}
.empty{color:var(--m);font-size:14px;text-align:center;padding:18px 0}
</style></head><body>
)P1",
R"P2(<header>
  <h1><span class="dot" id="dot"></span>Biblia</h1>
  <select id="ver" aria-label="Versión"></select>
</header>
<main>
  <div class="card" id="live">
    <div class="lbl"><span class="dot" id="liveDot"></span><span id="liveLbl">Nada en vivo</span></div>
    <div id="liveRef"></div>
    <div id="liveText"></div>
    <div class="row" style="margin-top:12px">
      <button class="red" id="btnClear">Limpiar texto</button>
      <button id="btnReshow">Proyectar seleccionado</button>
    </div>
  </div>

  <div class="card srch">
    <div class="lbl" style="margin-bottom:8px">Buscar</div>
    <form id="sf" autocomplete="off">
      <input id="q" type="search" enterkeyhint="go" placeholder="Juan 3:16 · jn 3 16 · una palabra">
      <button class="pri sm" type="submit">Ir</button>
    </form>
    <div id="res"></div>
  </div>

  <details class="card" id="navCard" open>
    <summary><span class="lbl">Libro y capítulo</span><span id="navTitle" style="font-weight:700;font-size:14px"></span></summary>
    <div class="row" style="margin-top:12px">
      <select id="book" aria-label="Libro" style="flex:2"></select>
      <select id="chap" aria-label="Capítulo" style="flex:1"></select>
    </div>
    <div class="chapnav">
      <button id="chPrev">◀ Cap. anterior</button>
      <button id="chNext">Cap. siguiente ▶</button>
    </div>
    <div id="verses"><div class="empty">Cargando…</div></div>
  </details>
</main>

<div class="bar">
  <button id="btnPrev">◀ Anterior</button>
  <button class="pri" id="btnNext">Siguiente ▶</button>
</div>

<div id="pinBox"><div class="card">
  <div style="font-size:18px;font-weight:800">PIN de ProyecThor</div>
  <div style="color:var(--m);font-size:13px">Lo encuentras en Red → Celular</div>
  <input id="pinIn" inputmode="numeric" maxlength="6" placeholder="••••••">
  <button class="pri" id="pinOk">Conectar</button>
</div></div>
<div id="toast"></div>
)P2",
R"P3(<script>
const $=id=>document.getElementById(id);
let pin=new URLSearchParams(location.search).get('pin')||localStorage.getItem('pt_pin')||'';
let S={}, books=[], booksVer=-1, curBook=-1, curCh=-1, verses=[], lastAct=-2, busy=false, tq=null, lastRes=null;

function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(t._h);t._h=setTimeout(()=>t.classList.remove('show'),1800);}
function buzz(){try{navigator.vibrate&&navigator.vibrate(12);}catch(e){}}
function showPin(v){$('pinBox').classList.toggle('show',v);if(v){$('pinIn').value=pin;setTimeout(()=>$('pinIn').focus(),50);}}

async function api(a,args={},post=false){
  if($('pinBox').classList.contains('show'))throw new Error('pin');
  const o={headers:{'X-Sync-Token':pin}};let u='/api/'+a;
  if(post){o.method='POST';o.headers['Content-Type']='application/json';o.body=JSON.stringify(args);}
  else{const q=new URLSearchParams(args).toString();if(q)u+='?'+q;}
  const r=await fetch(u,o);
  if(r.status===401){showPin(true);throw new Error('pin');}
  if(r.status===429){showPin(true);toast('Demasiados intentos, espera 1 min');throw new Error('pin');}
  if(!r.ok)throw new Error('HTTP '+r.status);
  $('dot').classList.add('on');
  return r.json();
}
async function act(a,args){if(busy)return;busy=true;buzz();try{applyState(await api(a,args||{},true));}catch(e){if(e.message!=='pin')toast('Sin conexión con ProyecThor');}finally{busy=false;}}

function fillVersions(){
  const sel=$('ver');const names=S.versions||[];
  if(sel.options.length!==names.length){sel.innerHTML='';names.forEach((n,i)=>{const o=document.createElement('option');o.value=i;o.textContent=n;sel.appendChild(o);});}
  sel.value=S.version;
}
async function loadBooks(){
  const r=await api('books');books=r.books||[];booksVer=r.version;
  const sel=$('book');sel.innerHTML='';
  const gAT=document.createElement('optgroup');gAT.label='Antiguo Testamento';
  const gNT=document.createElement('optgroup');gNT.label='Nuevo Testamento';
  books.forEach((b,i)=>{const o=document.createElement('option');o.value=i;o.textContent=b.n;(b.nt?gNT:gAT).appendChild(o);});
  if(gAT.children.length)sel.appendChild(gAT);if(gNT.children.length)sel.appendChild(gNT);
  curBook=-1;curCh=-1;
}
function fillChapters(){
  const sel=$('chap');const n=(books[curBook]||{}).c||0;
  if(sel.options.length!==n){sel.innerHTML='';for(let c=1;c<=n;c++){const o=document.createElement('option');o.value=c;o.textContent='Cap. '+c;sel.appendChild(o);}}
  sel.value=curCh;
}
async function loadChapter(b,c){
  const r=await api('chapter',{book:b,ch:c});
  curBook=r.book;curCh=r.ch;verses=r.verses||[];lastAct=-2;
  $('book').value=curBook;fillChapters();
  $('navTitle').textContent=(r.name||'')+' '+curCh;
  renderVerses();
}
function renderVerses(){
  const box=$('verses');box.innerHTML='';
  if(!verses.length){box.innerHTML='<div class="empty">Sin versículos</div>';return;}
  verses.forEach(v=>{
    const d=document.createElement('div');d.className='v';d.dataset.n=v.n;
    const n=document.createElement('span');n.className='n';n.textContent=v.n;
    const t=document.createElement('span');t.textContent=v.t;
    d.appendChild(n);d.appendChild(t);
    d.onclick=()=>act('goto',{book:curBook,ch:curCh,verse:v.n,project:1});
    box.appendChild(d);
  });
  markVerses();
}
function markVerses(){
  const L=S.live||{};const here=S.book===curBook&&S.chapter===curCh;
  const liveHere=S.liveIsBible&&L.book===curBook&&L.ch===curCh;
  let actEl=null;
  document.querySelectorAll('.v').forEach(d=>{
    const n=+d.dataset.n;
    const a=here&&S.verse===n, l=liveHere&&n>=L.v&&n<=(L.ve>0?L.ve:L.v);
    d.classList.toggle('act',a&&!l);d.classList.toggle('live',l);
    if(a)actEl=d;
  });
  const key=here?S.verse:-1;
  if(actEl&&key!==lastAct)actEl.scrollIntoView({block:'center',behavior:lastAct===-2?'auto':'smooth'});
  lastAct=key;
}
)P3",
R"P4(async function applyState(s){
  if(!s||s.error){if(s&&s.error)toast(s.error);return;}
  S=s;fillVersions();
  const on=!!(S.liveText&&S.liveText.length);
  $('live').classList.toggle('on',on);$('liveDot').classList.toggle('on',on);
  $('liveLbl').textContent=on?'En vivo':'Nada en vivo';
  $('liveRef').textContent=on?(S.liveRef||''):'';
  $('liveText').textContent=on?S.liveText:'';
  if(!S.ready){
    if(!$('openBible')){const b=$('verses');b.innerHTML='<div class="empty">La Biblia aún no está abierta en ProyecThor</div>';
      const x=document.createElement('button');x.id='openBible';x.className='pri';x.style.width='100%';x.textContent='Abrir Biblia';x.onclick=()=>act('open');b.appendChild(x);}
    booksVer=-1;return;
  }
  if(booksVer!==S.version)await loadBooks();
  if(S.book>=0&&(S.book!==curBook||S.chapter!==curCh))await loadChapter(S.book,S.chapter);
  else markVerses();
}
async function poll(){if(busy||document.hidden)return;try{await applyState(await api('state'));}catch(e){$('dot').classList.remove('on');}}

// ── Búsqueda ──
function hideRes(){$('res').classList.remove('show');}
function renderRes(r){
  lastRes=r;const box=$('res');box.innerHTML='';
  const items=r.items||[];
  if(!items.length){box.innerHTML='<div class="hint">Sin resultados</div>';box.classList.add('show');return;}
  if(r.kind==='words'){const h=document.createElement('div');h.className='hint';h.textContent=r.total+' resultado'+(r.total===1?'':'s')+(r.total>items.length?' (mostrando '+items.length+')':'');box.appendChild(h);}
  items.forEach(it=>{
    const d=document.createElement('div');d.className='it';
    const b=document.createElement('b');b.textContent=it.label;d.appendChild(b);
    if(r.kind==='ref'){
      const k=document.createElement('span');k.className='k';k.textContent=['LIBRO','CAPÍTULO','PROYECTAR'][it.type];b.prepend(k);
      if(it.detail){const s=document.createElement('span');s.textContent=it.detail;d.appendChild(s);}
    }else{
      const s=document.createElement('span');s.append(it.before||'');const m=document.createElement('mark');m.textContent=it.match||'';s.appendChild(m);s.append(it.after||'');d.appendChild(s);
    }
    d.onclick=()=>pick(r.kind,it);
    box.appendChild(d);
  });
  box.classList.add('show');
}
function pick(kind,it){
  hideRes();
  if(kind==='words'){$('q').blur();act('goto',{book:it.book,ch:it.ch,verse:it.verse,project:1});return;}
  if(it.type===0){$('q').value=it.label+' ';$('q').focus();act('goto',{book:it.book,ch:1});search();return;}
  if(it.type===1){$('q').value=it.label+':';$('q').focus();act('goto',{book:it.book,ch:it.ch});search();return;}
  $('q').value=it.label;$('q').blur();act('project_ref',{q:it.label});
}
async function search(){
  const q=$('q').value.trim();
  if(q.length<2){hideRes();lastRes=null;return null;}
  try{const r=await api('search',{q});if($('q').value.trim()===q)renderRes(r);return r;}catch(e){return null;}
}
$('q').addEventListener('input',()=>{clearTimeout(tq);tq=setTimeout(search,220);});
$('q').addEventListener('focus',()=>{if(lastRes&&$('q').value.trim().length>=2)$('res').classList.add('show');});
$('sf').addEventListener('submit',async e=>{
  e.preventDefault();clearTimeout(tq);
  const r=await search();
  if(r&&r.kind==='ref'&&r.items&&r.items.length)pick('ref',r.items[0]);
});
document.addEventListener('click',e=>{if(!e.target.closest('.srch'))hideRes();});

// ── Controles ──
$('btnNext').onclick=()=>act('next');
$('btnPrev').onclick=()=>act('prev');
$('btnClear').onclick=()=>act('clear');
$('btnReshow').onclick=()=>act('project');
$('live').onclick=e=>{if(!e.target.closest('button'))$('live').classList.toggle('open');};
$('ver').onchange=e=>{toast('Cambiando versión…');act('version',{idx:+e.target.value});};
$('book').onchange=e=>act('goto',{book:+e.target.value,ch:1});
$('chap').onchange=e=>act('goto',{book:curBook,ch:+e.target.value});
$('chPrev').onclick=()=>act('chapter_step',{dir:-1});
$('chNext').onclick=()=>act('chapter_step',{dir:1});
$('pinOk').onclick=()=>{pin=$('pinIn').value.trim();localStorage.setItem('pt_pin',pin);showPin(false);poll();};
$('pinIn').addEventListener('keydown',e=>{if(e.key==='Enter')$('pinOk').click();});
document.addEventListener('keydown',e=>{if(e.target.tagName==='INPUT'||e.target.tagName==='SELECT')return;
  if(e.key==='ArrowRight'||e.key===' '){e.preventDefault();act('next');}else if(e.key==='ArrowLeft'){e.preventDefault();act('prev');}});
document.addEventListener('visibilitychange',poll);
if(pin)localStorage.setItem('pt_pin',pin);
poll();setInterval(poll,1500);
</script></body></html>
)P4"
};

std::string BuildPage() {
    std::string html;
    for (const char* part : kPageParts) html += part;
    return html;
}

} // namespace

SlintBibleRemote::~SlintBibleRemote() {
    Stop();
}

void SlintBibleRemote::SetHandler(Handler h) {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_Handler = std::move(h);
}

void SlintBibleRemote::SetPinProvider(std::function<std::string()> fn) {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_PinFn = std::move(fn);
}

bool SlintBibleRemote::Start(int port) {
    std::lock_guard<std::mutex> life(m_LifecycleMutex);
    if (m_Running.load() && m_HttpThread.joinable() && !m_HttpDone.load()) return true;
    StopLocked(); // limpia un hilo/servidor anterior que hubiera terminado solo

    auto* svr = new httplib::Server();
    // Límites: cuerpos JSON diminutos; evita leer ~100 MB antes de autenticar.
    svr->set_payload_max_length(64 * 1024);
    svr->set_read_timeout(5, 0);
    svr->set_write_timeout(5, 0);
    svr->set_keep_alive_max_count(20);
    SetupRoutes(*svr);
    if (!svr->bind_to_port("0.0.0.0", port)) {
        delete svr;
        return false; // puerto ocupado
    }
    m_Port    = port;
    m_BaseURL = "http://" + DetectLanIPv4() + ":" + std::to_string(port);
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        m_ServerPtr = svr;
    }
    m_HttpDone.store(false);
    m_Running.store(true);
    m_HttpThread = std::thread(&SlintBibleRemote::HttpThreadFunc, this, port);
    return true;
}

void SlintBibleRemote::Stop() {
    std::lock_guard<std::mutex> life(m_LifecycleMutex);
    StopLocked();
}

void SlintBibleRemote::StopLocked() {
    httplib::Server* svr = nullptr;
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        svr = static_cast<httplib::Server*>(m_ServerPtr);
    }
    // stop() solo actúa cuando listen ya está activo: reintentar hasta que el hilo termine.
    if (svr) {
        while (m_HttpThread.joinable() && !m_HttpDone.load()) {
            svr->stop();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (m_HttpThread.joinable()) m_HttpThread.join();
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        delete static_cast<httplib::Server*>(m_ServerPtr);
        m_ServerPtr = nullptr;
    }
    m_Running.store(false);
}

std::string SlintBibleRemote::RunOnUiThread(const std::string& action, const std::string& argsJson, bool& ok) {
    Handler h;
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        h = m_Handler;
    }
    ok = false;
    if (!h) return "{\"error\":\"sin manejador\"}";

    auto prom = std::make_shared<std::promise<std::string>>();
    auto fut  = prom->get_future();
    try {
        slint::invoke_from_event_loop([h, prom, action, argsJson]() {
            try {
                prom->set_value(h(action, argsJson));
            } catch (...) {
                prom->set_value("{\"error\":\"error interno\"}");
            }
        });
    } catch (...) {
        return "{\"error\":\"app no disponible\"}";
    }
    // Timeout: nunca dejamos el hilo HTTP colgado (p. ej. al cerrar la app).
    if (fut.wait_for(std::chrono::seconds(4)) != std::future_status::ready) {
        return "{\"error\":\"tiempo de espera agotado\"}";
    }
    ok = true;
    return fut.get();
}

void SlintBibleRemote::SetupRoutes(httplib::Server& server) {
    httplib::Server* svr = &server;
    const std::string page = BuildPage();

    auto checkToken = [this](const httplib::Request& req, httplib::Response& res) -> bool {
        std::function<std::string()> pinFn;
        {
            std::lock_guard<std::mutex> lk(m_Mutex);
            pinFn = m_PinFn;
        }
        return AuthorizePin(pinFn ? pinFn() : std::string(), req, res);
    };

    svr->Get("/", [page](const httplib::Request&, httplib::Response& res) {
        res.set_header("Cache-Control", "no-store");
        res.set_content(page, "text/html; charset=utf-8");
    });

    auto apiHandler = [this, checkToken](const httplib::Request& req, httplib::Response& res) {
        if (!checkToken(req, res)) return;
        const std::string action = req.matches.size() > 1 ? std::string(req.matches[1]) : std::string();

        // Parámetros: query string + cuerpo JSON (si lo hay).
        nlohmann::json args = nlohmann::json::object();
        for (const auto& p : req.params) {
            if (p.first != "pin") args[p.first] = p.second;
        }
        if (!req.body.empty()) {
            auto body = nlohmann::json::parse(req.body, nullptr, false);
            if (body.is_object()) {
                for (auto it = body.begin(); it != body.end(); ++it) args[it.key()] = it.value();
            }
        }

        bool ok = false;
        std::string out = RunOnUiThread(action, args.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), ok);
        res.status = ok ? 200 : 503;
        res.set_header("Cache-Control", "no-store");
        res.set_content(out, "application/json; charset=utf-8");
    };
    svr->Get(R"(/api/(\w+))", apiHandler);
    svr->Post(R"(/api/(\w+))", apiHandler);

}

void SlintBibleRemote::HttpThreadFunc(int /*port*/) {
    httplib::Server* svr = nullptr;
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        svr = static_cast<httplib::Server*>(m_ServerPtr);
    }
    try {
        if (svr) svr->listen_after_bind();
    } catch (...) {
    }
    m_Running.store(false);
    m_HttpDone.store(true);
}

} // namespace ProyecThor::SlintUI
