// Windvale, an original two-screen input test for the Studio build.
// Run with Node and sharp. Generates a homebrew .nds without any firmware or commercial ROM.
const fs=require('node:fs');
const path=require('node:path');
const sharp=require('sharp');
const rom=Buffer.alloc(256*1024);
const word=(offset,value)=>rom.writeUInt32LE(value>>>0,offset);
const half=(offset,value)=>rom.writeUInt16LE(value&65535,offset);
const arm9=0x200,arm7=0x32200,base=0x02000000,shared=0x02300000;
const pixels=0x1800, frame=256*192*2;
rom.write('WINDVALE    ####',0,'ascii');
rom[0x14]=1;
[arm9,base,base,arm7-arm9,arm7,0x02380000,0x02380000,28].forEach((v,i)=>word(0x20+i*4,v));
const banner=0x32400;
word(0x68,banner);word(0x80,banner+0x840);
word(0x84,0x200);

// Tiny ARM instruction emitter. ARM7 mirrors the X/Y keys for ARM9.
[0xe59f000c,0xe59f100c,0xe1d020b0,0xe5812000,0xeafffffc,0x04000136,shared].forEach((v,i)=>word(arm7+i*4,v));
let pc=arm9,pool=0xd00;
function emit(code){word(pc,code);pc+=4}
function load(reg,value){
  if(pool>=pixels||pool-pc-8>4095) throw Error('ARM literal overflow');
  emit(0xe59f0000|(reg<<12)|(pool-pc-8));
  word(pool,value);pool+=4;
}
function store(addr,value,short=false){
  load(0,addr);load(1,value);emit(short?0xe1c010b0:0xe5801000);
}
function branch(target,condition=14){emit((condition<<28)|0xa000000|(((target-pc-8)/4)&0xffffff))}
store(0x04000304,0x8203,true); // Power both 2D engines.
store(0x04000240,0x00840081); // VRAM A and C as main and sub background memory.
for(const [i,destination] of [0x06000000,0x06200000].entries()){
  const io=0x04000000+i*4096;
  store(io+0x0c,0x4084,true); // 256x256 direct color BG2.
  store(io+0x20,256,true);
  store(io+0x26,256,true);
  load(0,base+pixels-arm9+frame*i);load(1,destination);load(2,frame/4);
  const copy=pc;
  emit(0xe4903004);emit(0xe4813004);emit(0xe2522001);branch(copy,1);
  store(io,0x10405);
}
// The 12 indicators under the map light up when DS keys are pressed.
load(0,0x04000130);load(1,shared);load(2,0xcff0cff0);load(3,0xae2fae2f);
const loop=pc;
emit(0xe1d040b0);emit(0xe5915000);
const names=['A','B','X','Y','L','R','<','^','v','>','-','+'];
const keys=[0,1,10,11,9,8,5,6,7,4,2,3];
keys.forEach((bit,i)=>{
  load(6,0x06200000+(187*256+4+21*i)*2);
  load(7,1<<(bit%10));
  emit(bit>=10?0xe1150007:0xe1140007); // tst r5/r4,r7
  for(let row=0;row<3;row++)for(let n=0;n<6;n++){
    emit(0x05862000+n*4+row*512);emit(0x15863000+n*4+row*512);
  }
});
load(6,8000);emit(0xe2566001);branch(pc-4,1);branch(loop);
if(pc>=0xd00)throw Error('ARM code overflow');
const font={A:'25755',B:'65656',X:'55255',Y:'55222',L:'44447',R:'65655','<':'12421','^':'25000',v:'00052','>':'42124','-':'00700','+':'02720'};
async function build(){
  const rgb=await sharp(path.join(__dirname,'windvale.png')).resize(256,384).removeAlpha().raw().toBuffer();
  // DS icon in 8 × 8 tiles, four bits per pixel. Crop the adventurer from the top screen.
  half(banner,1);
  const colors=[0,0x261d2e,0x61212b,0x95222c,0xdc2b25,0xff653b,0x685447,0xa37e51,0xffce73,0x2b7972,0x2ebfc1,0x86daed,0xdbeedf,0x527928,0x99cc2c,0xf3ee53]
    .map(c=>[c>>16,(c>>8)&255,c&255]);
  colors.forEach(([r,g,b],i)=>half(banner+0x220+2*i,(r>>3)|((g>>3)<<5)|((b>>3)<<10)));
  for(let y=0;y<32;y++)for(let x=0;x<32;x++){
    let best=Infinity,index=0;
    const p=((91+2*y)*256+58+2*x)*3;
    for(let i=1;i<16;i++){
      const d=colors[i].reduce((sum,c,j)=>sum+(c-rgb[p+j])**2,0);
      if(d<best){best=d;index=i}
    }
    const k=((y>>3)*4+(x>>3))*64+(y%8)*8+x%8;
    rom[banner+32+(k>>1)]|=index<<((k&1)*4);
  }
  for(let i=0;i<6;i++)rom.write('Windvale',banner+0x240+i*256,256,'utf16le');
  for(let i=0;i<256*384;i++)half(pixels+i*2,0x8000|(rgb[3*i]>>3)|((rgb[3*i+1]>>3)<<5)|((rgb[3*i+2]>>3)<<10));
  const map=(x,y,c)=>half(pixels+frame+(256*y+x)*2,c);
  for(let y=173;y<192;y++)for(let x=0;x<256;x++)map(x,y,0x9042);
  names.forEach((name,i)=>[...font[name]].forEach((bits,y)=>{
    for(let x=0;x<6;x++)if(+bits&(4>>(x>>1)))for(let dy=0;dy<2;dy++)map(7+i*21+x,175+y*2+dy,0xffff);
  }));
  fs.writeFileSync(path.join(__dirname,'../native/Windvale.nds'),rom);
}
build().catch(e=>{console.error(e);process.exitCode=1});
