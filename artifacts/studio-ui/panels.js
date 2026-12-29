'use strict';

let returnSheet='';
function closePanel() {
  if(!dialog.open)return;
  body.append($('#toast'));
  dialog.close();
  dialog.innerHTML='';
  root.dataset.theme=prefs.theme;
  listening='';
  returnSheet='';
}
function modal(title,glyph,html,footer='',cls='') {
  hideMenu();
  listening='';
  $('#toast').hidden=true;
  body.append($('#toast'));
  dialog.className=cls;
  const back=returnSheet?ib('catalog:'+returnSheet,'ArrowLeft','Назад к компонентам'):'';
  dialog.innerHTML=`<header class="modalhead">${back}${icon(glyph)}<h2 id="modalName">${esc(title)}</h2>
    <div class="grow"></div>${ib('close','X','Закрыть')}</header>
    <div class="modalbody">${html}</div>${footer?`<footer class="modalfoot">${footer}</footer>`:''}`;
  if(!dialog.open)dialog.showModal();
  else $('.modalhead button').focus();
}
function dismissOnBackdrop(e) {
  if(e.target!==dialog)return;
  const r=dialog.getBoundingClientRect();
  if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)closePanel();
}
const details = rows=>`<div class="details">${rows.map(([a,b])=>`<div><span>${esc(a)}</span><strong>${esc(b)}</strong></div>`).join('')}</div>`;
const actions = list=>`<div class="links">${list.map(([act,i,n])=>btn(act,i,n,'',!file&&/^(slots|shot|record|reset|info|eject|transfer)/.test(act)?'disabled':'')).join('')}</div>`;
const selectBox = (label,values,id='')=>`<label class="stacked">${esc(label)}<select id="${id}">${values.map(v=>`<option>${esc(v)}</option>`).join('')}</select></label>`;
const inputFile = (name,accept)=>`<label class="btn file">${icon('FolderOpen')}<span>${name}</span><input type="file" accept="${accept}" aria-label="${name}"></label>`;
function openPanel(id,v) {
  const close=btn('close','','Закрыть'), cancel=btn('close','','Отмена');
  const confirm=(title,desc,action,label,ic='CircleAlert')=>modal(title,ic,`<p>${desc}</p>`,cancel+btn(action,'',label,'primary'));
  switch(id) {
    case 'error':modal('Формат не поддерживается','TriangleAlert','<p>Для этого макета выберите файл Nintendo DS с расширением .nds. Текущая сессия сохранена.</p>',cancel+btn('open','FolderOpen','Выбрать ROM','primary'));break;
    case 'eject':confirm('Закрыть ROM?','Время игры и позиция метки с последнего сохранения будут потеряны. Слоты останутся до перезагрузки страницы.','end','Закрыть ROM','Power');break;
    case 'reset':confirm('Перезапустить игру?','Таймер начнётся с нуля, а метка вернётся в исходную точку. Слоты сохранятся.','restart','Перезапустить','RotateCcw');break;
    case 'info':modal('Сведения о ROM','Info',`<div class="banner"></div>`+details([['Файл',file],['Система','Nintendo DS'],['Дисплеи','2 × 256 × 192'],['Видеовыход',prefs.output],['Время сессии',clock(elapsed)]])+`<p>На экранах показана вымышленная игра Windvale Chronicles. Из локального файла берётся только имя.</p>`,close);break;
    case 'about':modal('DeSmuME Studio','Gamepad2','<div class="banner"></div><p>Интерактивный макет Windows-версии эмулятора Nintendo DS. Вымышленная игра Windvale Chronicles показывает, как выглядят два экрана, управление и сохранения.</p><p>Ядро, звук, захват видео и отладчик не подключены. Данные хранятся до перезагрузки страницы.</p>',btn('guide','CircleHelp','Справка')+btn('catalog','Component','Компоненты','primary'));break;
    case 'guide':modal('Как пользоваться','CircleHelp',
      '<p>Нажмите на карту, чтобы переместить метку. Масштаб меняют кнопки + и −. Со сфокусированной картой работают стрелки.</p><p>Нажатие на пустой слот сохраняет время и карту. Нажатие на заполненный восстанавливает состояние. Shift и нажатие перезаписывают слот.</p>'+
      details([['Открыть ROM','Ctrl + O'],['Настройки','Ctrl + ,'],...sections.hotkeys[2].filter(f=>f.id).map(f=>[f.name,keyName(prefs[f.id])]),['Закрыть окно','Esc']]),
      close+btn('settings:hotkeys','Keyboard','Изменить клавиши','primary'));break;
    case 'slots':modal('Слоты сохранений','Save',`<p>Активный слот ${pad(activeSlot+1)} · ${keyName(prefs.hkSave)} для записи · ${keyName(prefs.hkLoad)} для загрузки</p>
      <div class="allslots">${renderSlots(true)}</div><p>Состояния демосцены доступны до перезагрузки страницы. Shift + клик перезаписывает слот.</p>`,close,'medium');break;
    case 'manage':modal('Слот '+pad(+v+1),'Save',details([['Состояние',clock(slots()[v].elapsed)],['Масштаб карты',slots()[v].zoom+'×']])+
      actions([['load:'+v,'FolderOpen','Загрузить'],['select:'+v,'Bookmark','Сделать активным'],['overwrite:'+v,'Save','Перезаписать'],['clear:'+v,'Trash2','Очистить']]),btn('slots','ArrowLeft','Все слоты'));break;
    case 'clear':confirm('Очистить слот '+pad(+v+1)+'?','Это состояние демосцены будет удалено.','delete:'+v,'Очистить','Trash2');break;
    case 'overwrite':confirm('Перезаписать слот '+pad(+v+1)+'?','Время и метка текущей сессии заменят сохранённые значения.','save:'+v,'Перезаписать','Save');break;
    case 'transfer':modal('Импорт и экспорт','FileInput',`<p>Демонстрация обмена данными. Файлы не читаются и не создаются.</p>
      ${selectBox('Тип данных',['Память картриджа (.dsv, .sav)','Состояние эмулятора (.dst)','База ADVANsCEne (.xml)'])}
      ${selectBox('Размер памяти',['Автоматически','4 Кбит','64 Кбит','512 Кбит','2 Мбит','4 Мбит','8 Мбит','64 Мбит'])}
      ${inputFile('Выбрать файл','.dsv,.sav,.dst,.xml')}`,cancel+btn('example','Download','Экспорт')+btn('example','Upload','Импорт','primary'));break;
    case 'record':
      if(recording)confirm('Завершить запись?','Идёт демонстрация записи '+esc(recording.format)+'. Видео и звук не сохраняются.','stopRec','Остановить','Video');
      else modal('Запись и воспроизведение','Video',`<p>Запись показана с помощью индикатора и таймера. Файлы не создаются.</p>
        ${selectBox('Формат',[prefs.capture,...['AVI','WAV','WAV (SPU)','DSM'].filter(s=>s!==prefs.capture)],'recType')}
        ${selectBox('Начало',[prefs.movie,prefs.movie==='С начала ROM'?'С текущего кадра':'С начала ROM'])}
        <label class="stacked">Автор<input value="${esc(prefs.author)}"></label><h3>Воспроизведение</h3>${inputFile('Выбрать фильм DSM','.dsm')}`,
        cancel+btn('startRec','CircleDot','Начать запись','primary'));break;
    case 'shot':
      modal('Снимок экранов','Camera',`<div class="shots"><div class="lcd"><div class="art landscape"></div></div><div class="lcd"><div class="art atlas"></div></div></div><p>Исходные иллюстрации демосцены без индикаторов, поворота и масштабирования.</p>`,
        close+`<a class="btn primary" target="_blank" rel="noopener" href="windvale.png">${icon('ExternalLink')}Открыть PNG</a>`,'medium');
      if(artworkUrl){
        const link=$('a',dialog);
        link.href=artworkUrl;
        link.download='Windvale.png';
        link.removeAttribute('target');
        link.innerHTML=icon('Download')+'Скачать PNG';
      }
      break;
  }
}

const toolPages={
  game:['Gamepad2','Читы и поиск',['Список читов','Поиск читов','Action Replay']],
  ram:['MemoryStick','Память и отладка',['Память','RAM Search','RAM Watch','Регистры','Дизассемблер']],
  gpu:['Layers','Видео и слои',['Слои GPU','Палитра','Тайлы','Карта','OAM','Матрицы','Свет']],
  sound:['AudioLines','Звуковые каналы',['Звуковые каналы']],
  fs:['Folder','NitroFS',['Файлы ROM']],
  lua:['Terminal','Консоль Lua',['Скрипты Lua','Консоль']]
};
const table = (headers,rows)=>`<div class="tablewrap"><table><thead><tr>${headers.map(h=>`<th>${esc(h)}</th>`).join('')}</tr></thead>
  <tbody>${rows.map(row=>`<tr>${row.map(c=>`<td>${esc(c)}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
const check = (s,on=true)=>`<label class="checkbox"><input type="checkbox" ${on?'checked':''}>${esc(s)}</label>`;
const repeat = (count,fn)=>Array.from({length:count},(_,i)=>fn(i));
function toolPreview(name) {
  const hex=i=>'0x'+(0x02004100+i*4).toString(16).padStart(8,'0').toUpperCase();
  const search=`<div class="formline">${selectBox('Размер',['8 бит','16 бит','32 бита'])}${selectBox('Сравнение',['Равно','Больше','Меньше','Изменилось'])}<label class="stacked">Значение<input type="number" value="128"></label>${btn('example','Search','Найти')}</div>`;
  switch(name){
    case 'Список читов':return check('Бесконечные монеты',false)+check('Показать всю карту')+check('Отключить все читы',false)+actions([['tools:game:2','Plus','Добавить код'],['example','Download','Экспорт']]);
    case 'Action Replay':return `${selectBox('Формат',['Action Replay','CodeBreaker','Внутренний'])}<label class="stacked">Описание<input placeholder="Название кода"></label><label class="stacked">Код<textarea rows="4" placeholder="XXXXXXXX YYYYYYYY"></textarea></label>${btn('example','Plus','Добавить')}`;
    case 'Регистры':return selectBox('Процессор',['ARM9','ARM7'])+table(['Регистр','Значение','Формат'],repeat(16,i=>['R'+i,hex(i),'HEX']));
    case 'Дизассемблер':return `<div class="formline">${selectBox('Процессор',['ARM9','ARM7'])}${selectBox('Набор команд',['ARM','Thumb'])}</div>`+table(['Адрес','Команда','Операнды'],repeat(10,i=>[hex(i),['MOV','ADD','CMP'][i%3],'R'+i+', R0']));
    case 'Память':return selectBox('Область',['ARM9','ARM7','VRAM'])+table(['Адрес','+00','+01','+02','+03'],repeat(12,i=>[hex(i),...repeat(4,n=>((n+11)*31*(i+3)%256).toString(16).padStart(2,'0').toUpperCase())]));
    case 'RAM Watch':return table(['Имя','Адрес','Значение'],[['Монеты',hex(0),128],['Жизни',hex(1),3]])+`<div class="formline"><label class="stacked">Адрес<input placeholder="0x00000000"></label>${btn('example','Plus','Добавить')}</div>`;
    case 'Слои GPU':return `<div class="links">${['Main','Sub'].map(g=>`<section><h3>${g} GPU</h3>`+['BG 0','BG 1','BG 2','BG 3','OBJ'].map(n=>check(n)).join('')+'</section>').join('')}</div>`;
    case 'Палитра':return selectBox('Банк',['Main BG','Sub BG','Main OBJ','Sub OBJ'])+`<div class="colors">${repeat(128,i=>`<i style="background:hsl(${(i%16)*22.5} 52% ${12+Math.floor(i/16)*10}%)"></i>`).join('')}</div>`;
    case 'Тайлы': case 'Карта':case 'OAM':return selectBox('Дисплей',['Main','Sub'])+'<div class="tiles"></div>'+details([['Область','VRAM A'],['Формат','256 цветов']]);
    case 'Матрицы':return selectBox('Матрица',['Проекция','Положение','Направление','Текстура'])+table(['X','Y','Z','W'],repeat(4,i=>repeat(4,n=>n===i?'1.000':'0.000')));
    case 'Свет':return repeat(4,i=>`<label class="row">Источник ${i+1}<input type="color" value="${['#ffd49e','#b9ceee','#f0f3ff','#141926'][i]}"></label>`).join('');
    case 'Звуковые каналы':return repeat(16,i=>`<div class="channel">${check('Канал '+pad(i+1),i<10)}<meter min="0" max="100" value="${i<10?(i*17+45)%98:0}"></meter><small>${i<8?'PCM':'PSG'}</small></div>`).join('');
    case 'Файлы ROM':return `<details open><summary>${esc(file||demoFile)}</summary>${['data','sound','maps'].map((n,i)=>`<details open><summary>${n}</summary><code>${['sprites.bin','windvale.sdat','valley.narc'][i]}</code></details>`).join('')}</details>`;
    case 'Скрипты Lua':return `${inputFile('Выбрать скрипт','.lua')}<label class="stacked">Редактор<textarea rows="6" spellcheck="false" placeholder="-- Lua"></textarea></label>${check('Перезапускать при изменении',false)}${btn('example','Play','Запустить')}`;
    case 'Консоль':return `<pre>[Studio] ${esc(file||'Нет ROM')}\n[Lua] Ожидание скрипта…</pre>${check('Поверх остальных окон',false)}`;
    default:return search+table(['Адрес','Сейчас','Ранее','Тип'],repeat(6,i=>[hex(i),128,122+i,'8 бит']));
  }
}
function showTools(id,index=0) {
  const [glyph,name,tabs]=toolPages[id];
  modal('Инструменты','Wrench',`<div class="settings"><div class="rail"><div id="tabs">${Object.entries(toolPages).map(([k,[i,n]])=>btn('tools:'+k,i,n,'plain',`aria-pressed="${id===k}"`)).join('')}</div></div>
    <div id="content"><h2>${name}</h2><p>Пример данных. Подключение к ядру и выполнение команд отключены.</p>
    <div class="pills">${tabs.map((n,i)=>btn('tools:'+id+':'+i,'',n,'plain',`aria-pressed="${+index===i}"`)).join('')}</div>
    <div class="toolview">${toolPreview(tabs[index])}</div></div></div>`,btn('close','','Закрыть'),'wide');
}

const sheets={
  ui:['SlidersHorizontal','Элементы управления'],
  states:['MonitorPlay','Состояния окна'],
  dialogs:['PanelsTopLeft','Диалоги'],
  preferences:['Settings','Настройки'],
  utilities:['Wrench','Инструменты'],
  style:['Palette','Стили и значки']
};
function examples(id) {
  switch(id){
    case 'ui':
      return `<h3 class="group">Кнопки и состояния</h3>
        <div class="samples">${btn('open','FolderOpen','Открыть ROM','primary')}${btn('settings','Settings','Настройки')}${btn('guide','CircleHelp','Справка','plain')}${ib('toast','Save','Сохранить')}${btn('','','Отключено','','disabled')}</div>
        <h3 class="group">Панель воспроизведения</h3>
        <div class="samples">${ib('pause',running?'Pause':'Play','Пауза и продолжение','primary icon')}${ib('step','StepForward','Следующий кадр')}${ib('reset','RotateCcw','Перезапустить')}${btn('fast','FastForward',speed+'×','plain')}<span class="vline"></span>
          ${ib('mute',prefs.sound?'Volume2':'VolumeX','Звук')}<input type="range" min="0" max="100" aria-label="Громкость" value="${prefs.sound?prefs.volume:0}" data-sample="sound"><output>${prefs.sound?prefs.volume:0}%</output></div>
        <h3 class="group">Формы</h3>
        <div class="samples forms"><label class="stacked">Поиск<input type="search" placeholder="Название параметра"></label>${selectBox('Видеовыход',['OpenGL','DirectDraw HW','DirectDraw SW'])}
          <label class="stacked">Число потоков<input type="number" value="4" min="1" max="16"></label>
          ${check('Сохранять пропорции')}<label class="checkbox"><input class="switch" type="checkbox" role="switch" checked>Таймер</label>
          <div class="line"><label class="checkbox"><input type="radio" name="side" checked>Слева</label><label class="checkbox"><input type="radio" name="side">Справа</label></div>
        </div><h3 class="group">Метки и индикаторы</h3>
        <div class="samples"><span class="status">Запущено</span><span class="status amber">На паузе</span><span class="status danger">Запись</span><span class="tag">Демо</span><kbd>F5</kbd><progress value=".65"></progress></div>
        <h3 class="group">Сообщения</h3><div class="samples">${btn('toast','CircleCheck','Успешное сохранение')}${btn('error','TriangleAlert','Ошибка файла')}</div>`;
    case 'states':
      return `<h3 class="group">Сессия</h3>`+actions([['state:demo','Play','В игре'],['state:paused','Pause','Пауза'],['state:empty','Inbox','Без ROM'],['state:fullscreen','Maximize','Полный экран']])+
        `<h3 class="group">Расположение экранов</h3><div class="choices layouts">${layouts.map(([,n],i)=>`<button data-do="state:${i}" aria-pressed="${prefs.layout===i}"><div class="scheme s${i}"><i></i><i></i></div>${n}</button>`).join('')}</div>
        <h3 class="group">Меню приложения</h3>`+actions(navItems.map(([k,n])=>['jump:'+k,'ChevronDown',n]));
    case 'dialogs':
      return '<h3 class="group">Файлы и сессия</h3>'+actions([['open','FolderOpen','Открыть ROM'],['info','Info','Сведения о ROM'],['slots','Save','Десять слотов'],['transfer','FileInput','Импорт и экспорт'],['shot','Camera','Снимок экранов'],['record','Video','Запись и фильмы']])+
        '<h3 class="group">Подтверждения и справка</h3>'+actions([['reset','RotateCcw','Перезапуск'],['eject','Power','Закрытие ROM'],['error','TriangleAlert','Ошибка формата'],['toast','CircleCheck','Уведомление'],['guide','CircleHelp','Справка'],['about','Info','О приложении']]);
    case 'preferences':return `<p>${allFields.length} параметров в ${Object.keys(sections).length} разделах. Для поиска по всем разделам откройте любой из них.</p>`+actions(Object.entries(sections).map(([k,[i,n]])=>['settings:'+k,i,n]));
    case 'utilities':return Object.entries(toolPages).map(([k,[i,n,tabs]])=>`<h3 class="group">${n}</h3>`+actions(tabs.map((t,j)=>['tools:'+k+':'+j,i,t]))).join('');
    case 'style':return `<h3 class="group">Цвета темы «${themeNames[prefs.theme]}»</h3><div class="swatches">${['base','chrome','panel','raised','line','edge','text','soft','muted','accent','amber','danger'].map(k=>`<div><i style="background:var(--${k})"></i><b>--${k}</b><code>${getComputedStyle(root).getPropertyValue('--'+k)}</code></div>`).join('')}</div>
      <h3 class="group">Типографика</h3><div class="samples"><h1>Windvale Chronicles</h1><h2>Заголовок</h2><span>Основной текст</span><small>Подпись</small></div>
      <h3 class="group">Значки Lucide</h3><div class="symbols">${Object.keys(glyphs).map(n=>`<span title="${n}">${icon(n)}</span>`).join('')}</div>`;
  }
}
function catalog(id='ui') {
  returnSheet='';
  root.dataset.theme=prefs.theme;
  modal('Компоненты','Component',`<div class="settings"><div class="rail"><div id="tabs">${Object.entries(sheets).map(([k,[i,n]])=>btn('catalog:'+k,i,n,'plain',`aria-pressed="${id===k}"`)).join('')}</div></div>
    <div id="content"><h2>${sheets[id][1]}</h2>${examples(id)}</div></div>`,
    '<span class="footnote">DeSmuME Studio · Интерактивный макет</span><div class="grow"></div>'+btn('close','ArrowLeft','К эмулятору'),'wide');
  $$('#content input[type=range]').forEach(range);
  if(!file)$$('.samples button',dialog).filter(b=>['pause','step','fast','reset'].includes(b.dataset.do)).forEach(b=>b.disabled=true);
  returnSheet=id;
}
