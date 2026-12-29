// The index is persisted as Video/StudioTheme. Append new themes, keep existing IDs.
const studioThemes=[
  {
    name:'Лесной графит', base:'#101215',chrome:'#181b20',panel:'#1b1f24',raised:'#24292f',
    line:'#30353d',edge:'#414851',text:'#f2f4f6',soft:'#c7cdd5',muted:'#99a3b0',
    accent:'#7de3bc',ink:'#10291e',amber:'#f6c373',danger:'#ff8c8d',
    hover:'#30373d',selected:'#233934',slot:'#253631',well:'#080b0f'
  },{
    name:'Полночь', base:'#0e1020',chrome:'#181b30',panel:'#1e2137',raised:'#292e4b',
    line:'#363d61',edge:'#4a5077',text:'#f2f4f6',soft:'#ced0ec',muted:'#adb1cc',
    accent:'#abaaff',ink:'#151336',amber:'#f6c373',danger:'#ff8c8d',
    hover:'#373d5c',selected:'#2f3252',slot:'#2e324f',well:'#090b16'
  },{
    name:'Тёплый уголь', base:'#171412',chrome:'#211e1c',panel:'#27231f',raised:'#322d29',
    line:'#403933',edge:'#594c41',text:'#f2f4f6',soft:'#ded3ca',muted:'#bcaea2',
    accent:'#ffbd82',ink:'#2b1d13',amber:'#f6c373',danger:'#ff8c8d',
    hover:'#413933',selected:'#463526',slot:'#3d3227',well:'#0f0d0c'
  },{
    name:'Океан', base:'#06151f',chrome:'#0a202e',panel:'#0f293a',raised:'#163547',
    line:'#244456',edge:'#3c6074',text:'#eefaff',soft:'#c2e0ed',muted:'#97bbcc',
    accent:'#67d9ff',ink:'#042535',amber:'#ffce82',danger:'#ff9196',
    hover:'#204054',selected:'#164659',slot:'#173f50',well:'#030e16'
  },{
    name:'Сакура', base:'#1c101b',chrome:'#281724',panel:'#311e2e',raised:'#40283c',
    line:'#53364d',edge:'#734a6a',text:'#fff3f9',soft:'#edcfe1',muted:'#cba5be',
    accent:'#ff9ec8',ink:'#42132e',amber:'#ffd18b',danger:'#ff9788',
    hover:'#4d3046',selected:'#583047',slot:'#49273c',well:'#130a12'
  },{
    name:'Лайм', base:'#11150e',chrome:'#191f14',panel:'#21281b',raised:'#2d3723',
    line:'#3d4833',edge:'#566548',text:'#f3f8e9',soft:'#d2dec2',muted:'#acbc97',
    accent:'#bcf56b',ink:'#1a2c06',amber:'#ffd168',danger:'#ffa08a',
    hover:'#38442c',selected:'#384c20',slot:'#324223',well:'#0a0d08'
  },{
    name:'Обсидиан', base:'#000000',chrome:'#0b0b0c',panel:'#131315',raised:'#212124',
    line:'#303034',edge:'#4c4c51',text:'#ffffff',soft:'#d6d6da',muted:'#aaaab1',
    accent:'#f1f1f4',ink:'#0b0b0e',amber:'#ffd18b',danger:'#ff9297',
    hover:'#313135',selected:'#363639',slot:'#2a2a2e',well:'#000000'
  },{
    name:'Ледник',light:true,base:'#e8eff7',chrome:'#f2f6fc',panel:'#ffffff',raised:'#ebf2fa',
    line:'#d3dfed',edge:'#a5b8ce',text:'#162b44',soft:'#304c6a',muted:'#4f6580',
    accent:'#1259ac',ink:'#ffffff',amber:'#995400',danger:'#ac263a',
    hover:'#dce8f7',selected:'#d8eaff',slot:'#e1eeff',well:'#dae5f1'
  },{
    name:'Песок',light:true,base:'#f2ecdf',chrome:'#faf5eb',panel:'#fffcf6',raised:'#f4ecdf',
    line:'#e3d8c6',edge:'#c1ac92',text:'#392b23',soft:'#574435',muted:'#72604e',
    accent:'#a43c1c',ink:'#fffdf8',amber:'#8e5400',danger:'#ad2043',
    hover:'#ebdfcd',selected:'#f8dfca',slot:'#f9e6d6',well:'#e9dfcc'
  }
];

if(typeof module!=='undefined' && module.exports)module.exports=studioThemes;
else {
  // Scope preview colours to the miniature window, keeping the card in the current theme.
  const sheet=document.createElement('style');
  sheet.textContent=studioThemes.map(({name,light,...colors},id)=>{
    const selector=(id===0?':root,':'')+':root[data-theme="'+id+'"],.theme-window[data-theme="'+id+'"]';
    const tokens=Object.entries(colors).map(([key,color])=>'--'+key+':'+color).join(';');
    return selector+'{color-scheme:'+(light?'light':'dark')+';'+tokens+'}';
  }).join('\n');
  document.head.append(sheet);
}
