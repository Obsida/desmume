'use strict';
const $ = (s, scope=document) => scope.querySelector(s);
const $$ = (s, scope=document) => [...scope.querySelectorAll(s)];
const root = document.documentElement;
// Large data URLs exceed CSS variable limits. Reuse one blob across both LCDs and previews.
const embeddedArt=$('#embedded-art');
let artworkUrl;
if(embeddedArt){
  const raw=atob(embeddedArt.textContent.trim());
  const bytes=new Uint8Array(raw.length);
  for(let i=0;i<raw.length;i++)bytes[i]=raw.charCodeAt(i);
  artworkUrl=URL.createObjectURL(new Blob([bytes],{type:'image/png'}));
  root.style.setProperty('--art',`url("${artworkUrl}")`);
  embeddedArt.remove();
}
const dialog = $('#dialog'), menu = $('#menu'), body = document.body;
const esc = s => String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
function icon(name, size) {
  return `<svg class="i ${name}" viewBox="0 0 24 24" aria-hidden="true" ${size?`style="width:${size}px;height:${size}px"`:''}>${glyphs[name]}</svg>`;
}
function btn(action, glyph, label, cls='', extra='') {
  return `<button class="${cls}" data-do="${esc(action)}" ${extra}>${glyph?icon(glyph):''}${esc(label)}</button>`;
}
const ib = (action,glyph,label,cls='plain icon')=>btn(action,glyph,'',cls,`title="${esc(label)}" aria-label="${esc(label)}"`);
const pad = n=>String(n).padStart(2,'0');
const clock = seconds=>[seconds/3600,seconds/60%60,seconds%60].map(n=>pad(Math.floor(n))).join(':');
const keyName = code=>({Space:'Пробел',ShiftRight:'Правый Shift',ShiftLeft:'Левый Shift',Enter:'Ввод',ControlLeft:'Левый Ctrl',ControlRight:'Правый Ctrl',NumpadEnter:'Ввод на цифровой панели',ArrowLeft:'←',ArrowRight:'→',ArrowUp:'↑',ArrowDown:'↓'}[code]||code.replace(/^Key|^Digit/,''));
const clamp = (x,lo,hi)=>Math.max(lo,Math.min(hi,x));
function range(el) {el.style.setProperty('--pct',(el.value-el.min)*100/(el.max-el.min)+'%')}
function paintButton(id,glyph,label) {
  const b=$(id);
  b.title=label;
  b.setAttribute('aria-label',label);
  b.innerHTML=icon(glyph);
}
let noticeTimer;
function notify(msg, type='CircleCheck') {
  clearTimeout(noticeTimer);
  const el=$('#toast');
  (dialog.open ? dialog : body).append(el);
  el.innerHTML=icon(type)+esc(msg);
  el.hidden=false;
  noticeTimer=setTimeout(()=>el.hidden=true,2800);
}

const demoFile='Windvale Chronicles.nds';
const layouts=[['LayoutPanelLeft','Studio'],['Columns2','Рядом'],['Rows2','Вертикально'],['Monitor','Один экран']];
const speeds=[.25,.5,1,1.5,2,4,8];
const recent=[demoFile];
let file=demoFile, running=true, elapsed=1458, speed=1, activeSlot=0, recording=null;
let marker={x:.49,y:.31}, zoom=1, immersive=false, hudTimeout, last=performance.now();
let prefs={...defaults};
const saves=new Map([[demoFile, [
  {elapsed:1122,marker:{x:.37,y:.35},zoom:1,view:''},
  {elapsed:496,marker:{x:.81,y:.23},zoom:1.5,view:'town'},...Array(8).fill(null)
]]]);
function slots() {
  if(!saves.has(file)) saves.set(file,Array(10).fill(null));
  return saves.get(file);
}

function drawHUD() {
  $('.wave').innerHTML=Array.from({length:50},(_,i)=>
    `<i style="--h:${15+Math.round(75*Math.abs(Math.sin(i*.72)*Math.cos(i*.22)))}%"></i>`).join('');
  const heart=`<svg viewBox="0 0 15 14" shape-rendering="crispEdges" aria-hidden="true">
    <path d="M2 0h4v1h1v1h1V1h1V0h4v1h1v1h1v5h-1v1h-1v1h-1v1h-1v1h-1v1H9v1H8v1H7v-1H6v-1H5v-1H4v-1H3V9H2V8H1V7H0V2h1V1h1Z" fill="#331c2c"/>
    <path d="M2 1h4v1h1v1h1V2h1V1h4v1h1v5h-1v1h-1v1h-1v1h-1v1H9v1H8v1H7v-1H6v-1H5v-1H4V9H3V8H2V7H1V2h1Z" fill="#c52241"/>
    <path d="M2 1h4v1h1v1h1V2h1V1h4v4h-1v2h-1v1h-1v1H9v1H6V9H5V8H3V7H2V6H1V2h1Z" fill="#ff4945"/>
    <path d="M2 3h1V2h2v1H4v1H3v1H2Z" fill="#fff3cb"/></svg>`;
  $('#hearts').innerHTML=heart.repeat(3);
  $('#coins').innerHTML=`<svg viewBox="0 0 40 14" shape-rendering="crispEdges" aria-label="128 монет">
    <path fill="#422239" d="M3 0h6v1h2v2h1v8h-1v2H9v1H3v-1H1v-2H0V3h1V1h2Z"/>
    <path fill="#ffb01c" d="M3 1h6v1h1v1h1v8h-1v1H9v1H3v-1H2v-1H1V3h1V2h1Z"/>
    <path fill="#ffe057" d="M3 1h6v1h1v7H9v2H3v-1H1V3h1V2h1Z"/>
    <path fill="#fff8b6" d="M2 3h1V2h3v1H4v2H3v2H2Z"/><path fill="#ec881b" d="M5 4h2v6H5Z"/>
    <defs><path id="digits" fill-rule="evenodd" d="M17 3h2v8h-2V6h-2V4h2Zm5 0h6v5h-4v1h4v2h-6V6h4V5h-4Zm9 0h6v8h-6Zm2 1v2h2V4Zm0 4v2h2V8Z"/></defs>
    <use href="#digits" stroke="#291d31" stroke-width="2"/><use href="#digits" fill="white"/></svg>`;
}
function moveMarker() {
  const left=clamp(.5-marker.x*zoom,1-zoom,0), top=clamp(.5-marker.y*zoom,1-zoom,0);
  Object.assign($('#map').style,{left:left*100+'%',top:top*100+'%',width:zoom*100+'%',height:zoom*100+'%'});
  Object.assign($('#marker').style,{left:marker.x*100+'%',top:marker.y*100+'%'});
  $('#coords').textContent=`X ${String(Math.round(marker.x*255)).padStart(3,'0')}   Y ${String(Math.round(marker.y*191)).padStart(3,'0')}`;
  $('[data-do="zoom:1"]').disabled=zoom>=3;
  $('[data-do="zoom:-1"]').disabled=zoom<=1;
}
function point(e) {
  const r=$('#map').getBoundingClientRect();
  let x=clamp((e.clientX-r.left)/r.width,0,1),y=clamp((e.clientY-r.top)/r.height,0,1);
  for(let n=0;n<prefs.rotation;n+=90) [x,y]=[y,1-x];
  marker={x,y}; moveMarker();
}
$('#map').onpointerdown=e=>{
  if(e.button!==0||!running) return;
  $('#map').setPointerCapture(e.pointerId);
  point(e);
};
$('#map').onpointermove=e=>{if($('#map').hasPointerCapture(e.pointerId))point(e)};
$('#map').onkeydown=e=>{
  if(!running)return;
  if(e.key.startsWith('Arrow')){
    e.preventDefault();
    let dx=Number(e.key==='ArrowRight')-Number(e.key==='ArrowLeft');
    let dy=Number(e.key==='ArrowDown')-Number(e.key==='ArrowUp');
    for(let n=0;n<prefs.rotation;n+=90) [dx,dy]=[dy,-dx];
    marker={x:clamp(marker.x+dx/32,0,1),y:clamp(marker.y+dy/24,0,1)};
    moveMarker();
  }
};

function renderSlots(all=false) {
  const html=slots().slice(0,all?10:3).map((s,i)=>`<div class="slot ${s?'':'blank-slot'}">
    <button data-do="slot:${i}" title="${s?'Загрузить. Shift + клик для перезаписи':'Сохранить в этот слот'}" class="plain slotmain">
      <span class="preview ${s?s.view:'blank'}">${s?'':icon('Plus')}</span>
      <span><strong>Слот ${pad(i+1)}</strong><small>${s?clock(s.elapsed):'Пусто'}</small></span>
    </button>
    ${s?ib('load:'+i,'FolderOpen','Загрузить слот '+(i+1))+ib('manage:'+i,'Ellipsis','Действия со слотом '+(i+1)):ib('save:'+i,'Save','Сохранить в слот '+(i+1))}
  </div>`).join('');
  if(all) return html;
  $('#quick').innerHTML=html;
}
function save(i) {
  slots()[i]={elapsed,marker:{...marker},zoom,view:marker.x>.7?'town':''};
  activeSlot=i; renderSlots(); closePanel();
  notify('Состояние сохранено в слот '+pad(i+1));
}
function restore(i) {
  const s=slots()[i];
  if(!s) return notify('Слот пуст','Info');
  ({elapsed,marker,zoom}=s); activeSlot=i;
  closePanel(); moveMarker(); playback(true); notify('Загружен слот '+pad(i+1));
}

function arrange() {
  if(!file) return;
  const stage=$('#stage'), workspace=$('.workspace');
  const mode=prefs.layout, portrait=prefs.rotation%180!==0;
  const ratio=portrait?3/4:4/3;
  const compact=innerWidth<=760;
  const gap=compact?Math.min(14,prefs.gap):prefs.gap;
  const vertical=mode===2, one=mode===3;
  const reverse=prefs.left&&!one;
  stage.className='stage '+['studio','pair','stack','single'][mode]+(reverse?' reverse':'');
  stage.classList.toggle('centered',prefs.session&&mode===0);
  stage.style.setProperty('--gap',gap+'px');
  stage.style.setProperty('--ratio',ratio);
  stage.style.setProperty('--angle',prefs.rotation+'deg');
  stage.style.setProperty('--size',portrait?'133.33333%':'100%');
  const css=getComputedStyle(workspace);
  const chrome=['.appbar','.statusbar','.gamebar','#transport'].reduce((sum,id)=>sum+$(id).getBoundingClientRect().height,0);
  const height=immersive?innerHeight:Math.max(385,innerHeight-chrome-2*parseFloat(css.paddingTop)-2*parseFloat(css.gap));
  const available=$('main').clientWidth-2*parseFloat(getComputedStyle($('main')).paddingLeft);
  const fraction=mode===0?prefs.width/100:.5;
  // Keep the controls usable even when the LCDs are narrow (book orientation).
  const ideal=one ? height*ratio : vertical ? (height-gap)*ratio/2
    : compact ? available : height*ratio/(1-fraction)+gap;
  const width=Math.min(available,ideal);
  stage.style.setProperty('--second',(width-gap)*fraction+'px');
  stage.style.width=width+'px';
  workspace.style.width=Math.min(available,Math.max(914,width))+'px';
}
function visuals() {
  root.dataset.theme=prefs.theme;
  body.classList.toggle('flat',!prefs.bezels);
  body.classList.toggle('scan',prefs.filter==='Строки развёртки');
  body.classList.toggle('pixel',prefs.filter==='Чёткие пиксели');
  $('#sessionTime').hidden=!prefs.timer;
  $('#clock').hidden=!prefs.timer;
  $('.sub .vline').hidden=!prefs.timer;
  body.classList.toggle('labeled',prefs.labels);
  $('#primaryLCD').dataset.screen=prefs.swap?'Сенсорный экран':'Основной экран';
  $('#secondaryLCD').dataset.screen=prefs.swap?'Основной экран':'Сенсорный экран';
  $('.statusbar').hidden=!prefs.statusbar;
  $('#map').style.cursor=prefs.stylus?'crosshair':'none';
  $('#driver').textContent=prefs.output;
  $('#layout').innerHTML=icon(layouts[prefs.layout][0])+`<span>${layouts[prefs.layout][1]}</span>`+icon('ChevronDown');
  $('#layout').title='Расположение экранов';
  body.style.background=immersive&&prefs.black?'#000':'';
  const swap=prefs.swap;
  $('#primaryLCD').append(swap?$('#lower'):$('#upper'),$('#paused'));
  $('#secondaryLCD').append(swap?$('#upper'):$('#lower'));
  $('.workspace').hidden=!file;
  $('.empty').hidden=!!file;
  $('#game').textContent=file.replace(/\.nds$/i,'');
  $('#game').title=file;
  $('#stylus').hidden=!file;
  $('#record').classList.toggle('live',!!recording);
  $('#record span').textContent=recording?'Стоп':'Запись';
  paintButton('#full',immersive?'Minimize':'Maximize',immersive?'Выйти из полного экрана':'Полный экран');
  moveMarker(); volume(); playback(running); renderSlots(); arrange(); showBar();
}
function volume() {
  const v=prefs.sound?prefs.volume:0;
  paintButton('#mute',v>50?'Volume2':v?'Volume1':'VolumeX',v?'Выключить звук':'Включить звук');
  $('#volume').value=v; range($('#volume'));
  $('#level').value=v+'%';
}
$('#volume').oninput=e=>{prefs.volume=Number(e.target.value);prefs.sound=true;volume()};

function tick() {
  const now=performance.now();
  if(running) elapsed+=(now-last)*speed/1000;
  last=now;
  $('#elapsed').textContent=clock(elapsed);
  $('#sessionTime').textContent=clock(elapsed);
  $('#osd').textContent=[prefs.fps?$('#fps').textContent:'',prefs.frames?'Кадр '+Math.floor(elapsed*60):'',recording?'REC '+clock((now-recording.start)/1000):''].filter(Boolean).join(' · ');
}
function playback(on) {
  last=performance.now(); running=!!file&&on;
  body.classList.toggle('halted',!running);
  $('#paused').hidden=running;
  const title=running?'Пауза':'Продолжить';
  paintButton('#pause',running?'Pause':'Play',title+' ('+keyName(prefs.hkPause)+')');
  $('#runState').textContent=running?'Запущено':'На паузе';
  $('#rate').textContent=speed+'×';
  $('#fps').textContent=(running?Math.round(speed*60):0)+' FPS';
  $('#percent').textContent=(running?speed*100:0)+'%';
  tick();
}
function loadROM(name) {
  if(name&&!/\.nds$/i.test(name)) return openPanel('error');
  closePanel();
  if(!name&&immersive) fullscreen(false);
  if(name&&!recent.includes(name))recent.unshift(name);
  file=name; running=!!name; elapsed=name===demoFile?1458:0;
  activeSlot=0; speed=1; marker={x:.49,y:.31}; zoom=1; recording=null;
  visuals();
  if(name&&name!==demoFile)notify('Изменено только имя ROM. На экранах остаётся демосцена.','Info');
}
$('#rom').onchange=e=>{if(e.target.files[0])loadROM(e.target.files[0].name);e.target.value=''};
window.ondragover=e=>{e.preventDefault(); if(!dialog.open)$('#drop').hidden=false};
window.ondragleave=e=>{if(!e.relatedTarget)$('#drop').hidden=true};
window.ondrop=e=>{e.preventDefault();$('#drop').hidden=true; if(!dialog.open&&e.dataTransfer.files[0])loadROM(e.dataTransfer.files[0].name)};
function showBar() {
  clearTimeout(hudTimeout);
  body.classList.remove('hidebar');
  if(immersive&&prefs.autoHide) hudTimeout=setTimeout(()=>{
    if(menu.hidden&&!dialog.open&&!$('#volume').matches(':active'))body.classList.add('hidebar');
    else showBar();
  },prefs.delay*1000);
}
function fullscreen(on,native=true) {
  immersive=on; body.classList.toggle('immersive',on);
  if(on&&native&&root.requestFullscreen)root.requestFullscreen().catch(()=>notify('Полный экран внутри окна браузера','Info'));
  if(!on&&document.fullscreenElement)document.exitFullscreen().catch(()=>{});
  if(document.activeElement instanceof HTMLElement)document.activeElement.blur();
  visuals();
}
document.onfullscreenchange=()=>{if(!document.fullscreenElement&&immersive)fullscreen(false)};
window.onpointermove=e=>{if(immersive&&(e.movementX||e.movementY||e.pointerType!=='mouse'))showBar()};
window.onpointerdown=()=>{if(immersive)showBar()};
window.onkeydown=()=>{if(immersive)showBar()};

const navItems=[['file','Файл'],['emulation','Эмуляция'],['view','Вид'],['tools','Инструменты'],['help','Справка']];
function entries(id) {
  const cat=id=>['settings:'+id,...sections[id].slice(0,2)];
  const shortcut=k=>keyName(prefs['hk'+k]);
  return ({
    main:navItems.map(([id,n])=>['menu:'+id,'',n,'›']),
    file:[['open','FolderOpen','Открыть ROM','Ctrl+O'],['menu:recent','History','Недавние ROM','›'],['info','Info','Сведения о ROM'],'-',
      ['slots','Save','Слоты сохранений'],['save:'+activeSlot,'ArrowDownToLine','Быстрое сохранение',shortcut('Save')],['load:'+activeSlot,'History','Загрузить состояние',shortcut('Load')],
      ['transfer','FileInput','Импорт и экспорт'],'-',['shot','Camera','Снимок экранов',shortcut('Shot')],['record','Video','Запись и воспроизведение'],'-',['eject','Power','Закрыть ROM']],
    recent:[...recent.map((n,i)=>['recent:'+i,'File',n]),'-',['open','FolderOpen','Выбрать файл…']],
    emulation:[['pause',running?'Pause':'Play',running?'Пауза':'Продолжить',shortcut('Pause')],['step','StepForward','Следующий кадр',shortcut('Frame')],['reset','RotateCcw','Перезапустить'],'-',
      ['menu:speed','FastForward','Скорость',speed+'×  ›'],['mute',prefs.sound?'VolumeX':'Volume2',prefs.sound?'Выключить звук':'Включить звук'],'-',cat('core'),cat('graphics'),cat('audio'),cat('controls'),cat('firmware'),cat('slots')],
    view:[['menu:layout','LayoutPanelLeft','Расположение экранов','›'],['swap','ArrowLeftRight','Сменить сторону',shortcut('Swap')],['flip','Repeat2','Поменять содержимое'],['rotate','RotateCw','Повернуть на 90°'],['full','Maximize','Полный экран',shortcut('Full')],'-',cat('display'),cat('appearance'),cat('fullscreen')],
    tools:[['tools:game','Gamepad2','Читы и поиск'],['tools:ram','MemoryStick','Память и отладка'],['tools:gpu','Layers','Видеопамять и слои'],['tools:sound','AudioLines','Звуковые каналы'],['tools:fs','Folder','NitroFS'],['tools:lua','Terminal','Консоль Lua'],'-',cat('tools'),cat('paths'),['catalog','Component','Компоненты']],
    help:[['guide','CircleHelp','Как пользоваться'],cat('hotkeys'),['catalog','Component','Все компоненты'],['about','Info','О DeSmuME Studio']],
    speed:speeds.map(v=>['speed:'+v,v===speed?'Check':'',v+'×',v===1?'Обычная':'']),
    layout:[...layouts.map(([ic,n],i)=>['layout:'+i,ic,n,prefs.layout===i?'✓':'']),'-',cat('display')]
  })[id];
}
let anchor;
function hideMenu() {
  menu.hidden=true;
  anchor?.setAttribute('aria-expanded','false');
  anchor=null;
}
function showMenu(id,target) {
  if(target===anchor&&!menu.hidden)return hideMenu();
  const base=menu.contains(target)?anchor:target;
  hideMenu();
  anchor=base;
  anchor.setAttribute('aria-expanded','true');
  menu.innerHTML=entries(id).map(row=>{
    if(row==='-')return '<hr>';
    const [act,glyph,name,hint='']=row;
    const off=!file&&!/^(open|recent|menu|settings|catalog|guide|about|tools|layout|rotate|flip|swap)/.test(act);
    return `<button class="plain" data-do="${act}" ${off?'disabled':''}>${glyph?icon(glyph):'<i></i>'}<span>${esc(name)}</span><small>${esc(hint)}</small></button>`;
  }).join('');
  menu.hidden=false;
  const r=anchor.getBoundingClientRect();
  const x=r.left+menu.offsetWidth>innerWidth-10?r.right-menu.offsetWidth:r.left;
  const y=r.bottom+6+menu.offsetHeight>innerHeight-8?r.top-menu.offsetHeight-6:r.bottom+6;
  menu.style.left=clamp(x,8,innerWidth-menu.offsetWidth-8)+'px';
  menu.style.top=clamp(y,8,innerHeight-menu.offsetHeight-8)+'px';
  $('button:not(:disabled)',menu)?.focus({preventScroll:true});
}
function action(command,b,e={}) {
  const [id,v]=command.split(':');
  if(id==='menu')return showMenu(v,b);
  hideMenu();
  switch(id) {
    case 'open': closePanel();$('#rom').click(); break;
    case 'recent':loadROM(recent[v]); break;
    case 'demo':loadROM(demoFile); break;
    case 'end':loadROM(''); break;
    case 'pause':playback(!running); break;
    case 'step':elapsed+=1/60;playback(false);notify('Кадр '+Math.floor(elapsed*60),'StepForward');break;
    case 'restart':closePanel();elapsed=0;speed=1;marker={x:.49,y:.31};zoom=1;running=true;visuals();break;
    case 'speed':speed=Number(v);playback(running);break;
    case 'fast':speed=speed===1?2:1;playback(running);break;
    case 'mute':prefs.sound=!(prefs.sound&&prefs.volume);if(!prefs.volume)prefs.volume=75;volume();break;
    case 'layout':prefs.layout=Number(v);visuals();break;
    case 'swap':if(prefs.layout===3)prefs.swap=!prefs.swap;else prefs.left=!prefs.left;visuals();break;
    case 'flip':prefs.swap=!prefs.swap;visuals();break;
    case 'rotate':prefs.rotation=(prefs.rotation+90)%360;visuals();break;
    case 'zoom':zoom=clamp(zoom+Number(v)*.5,1,3);moveMarker();break;
    case 'full':fullscreen(!immersive);break;
    case 'slot':if(!slots()[v]||e.shiftKey)save(+v);else restore(+v);break;
    case 'save':save(+v);break;
    case 'load':restore(+v);break;
    case 'delete':slots()[v]=null;renderSlots();openPanel('slots');notify('Слот очищен');break;
    case 'select':activeSlot=+v;closePanel();notify('Выбран слот '+pad(activeSlot+1));break;
    case 'settings':settings(v);break;
    case 'tab':listening='';category=v;$('#search').value='';drawSettings();break;
    case 'bind':listenTo(v);break;
    case 'defaults':draft={...defaults};root.dataset.theme=draft.theme;listening='';drawSettings();notify('Нажмите «Применить», чтобы сохранить сброс','Info');break;
    case 'apply':prefs={...draft};closePanel();visuals();notify('Настройки применены');break;
    case 'close':closePanel();break;
    case 'startRec':recording={start:performance.now(),format:$('#recType').value};closePanel();visuals();break;
    case 'stopRec':recording=null;closePanel();visuals();notify('Демонстрация записи завершена');break;
    case 'example':notify('Демонстрация команды. Файлы не изменены.','Info');break;
    case 'toast':notify('Состояние сохранено в слот 01');break;
    case 'tools':showTools(v,command.split(':')[2]);break;
    case 'state':
      closePanel();
      if(v==='empty')loadROM('');
      else {
        if(!file)loadROM(demoFile);
        if(v==='fullscreen')fullscreen(true,false);
        else if(v==='paused'||v==='demo')playback(v==='demo');
        else {prefs.layout=+v;visuals()}
      }
      break;
    case 'jump':
      closePanel();
      if(immersive)fullscreen(false);
      showMenu(v,$('#nav [data-do="menu:'+v+'"]')||$('#nav button'));
      break;
    case 'catalog':catalog(v);break;
    default:openPanel(id,v);
  }
}
function navbar() {
  $('#nav').innerHTML=innerWidth<=960?ib('menu:main','Menu','Меню'):navItems.map(([id,n])=>btn('menu:'+id,'',n,'plain','aria-haspopup="true"')).join('');
}
document.addEventListener('pointerdown',e=>{
  if(!menu.hidden&&!menu.contains(e.target)&&!anchor.contains(e.target))hideMenu();
});
document.addEventListener('click',e=>{
  const b=e.target.closest('[data-do]');
  if(b&&!b.disabled)action(b.dataset.do,b,e);
  if(b?.closest('.samples')&&['pause','step','fast','mute'].includes(b.dataset.do))catalog();
});
dialog.onclick=dismissOnBackdrop;
dialog.oncancel=e=>{e.preventDefault();closePanel()};
dialog.oninput=e=>{
  const el=e.target;
  if(el.type==='file'&&el.files[0])el.previousElementSibling.textContent=el.files[0].name;
  if(el.dataset.sample==='sound'){
    prefs.sound=true;
    prefs.volume=Number(el.value);
    el.nextElementSibling.value=el.value+'%';
    range(el);
    volume();
  }
};
document.addEventListener('keydown',e=>{
  if(dialog.open){
    if(listening){e.preventDefault();assignKey(e.code)}
    return;
  }
  if(!menu.hidden){
    if(e.key==='Escape'){e.preventDefault();anchor.focus();hideMenu()}
    if(e.key==='Tab') hideMenu();
    if(e.key==='ArrowDown'||e.key==='ArrowUp'){
      e.preventDefault();
      const items=$$('button:not(:disabled)',menu);
      items[(items.indexOf(document.activeElement)+(e.key==='ArrowDown'?1:-1)+items.length)%items.length].focus();
    }
    return;
  }
  if(e.code==='Escape'&&immersive){e.preventDefault();fullscreen(false);return}
  if(e.ctrlKey||e.metaKey){
    if(e.code==='KeyO'||e.code==='Comma'){e.preventDefault();action(e.code==='KeyO'?'open':'settings')}
    return;
  }
  if(e.altKey||!file||e.repeat||e.target.matches('input,select,textarea'))return;
  if(e.code==='Space'&&e.target.matches('button:focus-visible'))return;
  const key=Object.entries({hkPause:'pause',hkFrame:'step',hkSave:'save:'+activeSlot,hkLoad:'load:'+activeSlot,hkFast:'fast',hkShot:'shot',hkFull:'full',hkSwap:'swap'}).find(([id])=>prefs[id]===e.code);
  if(key){e.preventDefault();action(key[1])}
});
window.onresize=()=>{hideMenu();navbar();arrange()};
window.onblur=()=>{if(prefs.blurPause&&running)playback(false)};
$$('[data-i]').forEach(node=>node.outerHTML=icon(node.dataset.i));
drawHUD();navbar();visuals();
setInterval(tick,200);
const params=new URLSearchParams(location.search);
if(params.get('view')==='empty')loadROM('');
else if(params.get('view')==='fullscreen')fullscreen(true,false);
else if(params.get('view')==='paused')playback(false);
if(params.has('settings'))settings(params.get('settings'));
else if(params.get('view')==='components'||location.hash==='#components')catalog();
else if(params.get('view')==='tools')showTools('ram');
