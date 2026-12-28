'use strict';
const catalog = [
 ['Pixel Rally','course','Évite les voitures. ↑ pour accélérer.'],
 ['Circuit Turbo','course','Change de voie et ramasse les éclairs.'],
 ['Cargo Run','course','Livre le fret en attrapant les caisses.'],
 ['Night Slalom','course','Passe entre les bornes, sans les toucher.'],
 ['Byte Serpent','snake','Prends les octets et évite ton corps.'],
 ['Comet Trail','snake','Traverse les bords et suis les comètes.'],
 ['Circuit Glouton','snake','Mange uniquement les carrés pleins.'],
 ['Labyrinthe Serpent','snake','Évite les murs et cherche les octets.'],
 ['Falling Tiles','blocks','↑ tourne, ↓ descend. Complète des lignes.'],
 ['Brique Turbo','blocks','Pose les briques avant qu’elles ne s’empilent.'],
 ['Fusion Pixel','blocks','Aligne trois blocs de même couleur.'],
 ['Colonnes Flash','blocks','↑ permute les couleurs. Forme des séries.'],
 ['Orbital Patrol','shoot','← → pour viser, ↑ pour tirer.'],
 ['Comet Shield','shoot','Protège la base. ↑ tire, ↓ change de rythme.'],
 ['Astro Rescue','rescue','Récupère les balises. Évite les astéroïdes.'],
 ['Magnet Sweep','rescue','Regroupe les noyaux. Évite les mines.'],
 ['Photon Paddle','paddle','Renvoie la balle, ← → pour bouger.'],
 ['Brick Foundry','paddle','Casse les briques avec la balle.'],
 ['Key Maze','maze','Trouve les clés puis rejoins la sortie.'],
 ['Neon Courier','maze','Livraison : va chercher le colis et dépose-le.']
];
const WIDTH=360,HEIGHT=200;
const limit=(v,min,max)=>Math.max(min,Math.min(max,v));
const colors=['#8af86e','#ffc252','#6ad9ff','#fd78ad'];

class Cartridge {
 constructor(index, seconds, seed=1361+index*9151) {
  this.index=index;this.family=catalog[index][1];
  this.infinite=seconds<=0;this.left=this.infinite?Infinity:seconds;this.age=0;this.score=0;this.seed=seed>>>0;
  this.keys=new Set();this.objects=[];this.flash=0;this.sound=null;
  this.spawn=0;this.motion=0;this.player={x:180,y:166};this.direction=[1,0];
  this.snake=[[8,6],[7,6],[6,6]];this.food=[13,6];
  this.board=Array.from({length:12},()=>Array(10).fill(0));
  this.piece=this.newPiece();
  this.ball={x:180,y:126,vx:92,vy:-104};
  this.bricks=Array.from({length:27},(_,i)=>({x:38+i%9*32,y:26+Math.floor(i/9)*14,on:true}));
  this.maze=Array.from({length:7},(_,y)=>Array.from({length:15},(_,x)=>
      x>0&&x<14&&y>0&&y<6&&x%3===0&&y!==1+((x+index)%4)));
  this.tile=[1,3];this.goal=[13,3];this.package=[2,2];this.carry=false;this.keysFound=0;
 }
 random(){this.seed=(Math.imul(this.seed,1664525)+1013904223)>>>0;return this.seed/4294967296;}
 award(n){this.score=Math.max(0,this.score+n);if(n>=30)this.sound?.(1);}
 penalty(n){this.score=Math.max(0,this.score-n);this.flash=.16;this.sound?.(0);}
 input(key,down){
  if(!down){this.keys.delete(key);return;}
  if(this.keys.has(key))return;
  this.keys.add(key);
  const x=key==='ArrowLeft'?-1:key==='ArrowRight'?1:0;
  const y=key==='ArrowUp'?-1:key==='ArrowDown'?1:0;
  if(this.family==='snake'&&(x||y)&&!(x===-this.direction[0]&&y===-this.direction[1])) this.direction=[x,y];
  if(this.family==='blocks') {
   if(x&&!this.collide(this.piece,this.piece.x+x,this.piece.y))this.piece.x+=x;
   if(y<0)this.rotate();
   if(y>0)this.drop();
  }
  if(this.family==='maze')this.walk(x,y);
 }
 tick(dt){
  if(!this.infinite&&this.left<=0)return;
  dt=this.infinite?dt:Math.min(this.left,dt);if(!this.infinite)this.left-=dt;this.age+=dt;this.flash=Math.max(0,this.flash-dt);
  if(this.family==='course')this.course(dt);
  else if(this.family==='snake')this.crawl(dt);
  else if(this.family==='blocks'){this.motion+=dt;if(this.motion>(this.index===9?.36:.56)){this.motion=0;this.drop();}}
  else if(this.family==='shoot')this.shoot(dt);
  else if(this.family==='rescue')this.rescue(dt);
  else if(this.family==='paddle')this.paddle(dt);
 }
 axis(a,b){return Number(this.keys.has(b))-Number(this.keys.has(a));}
 course(dt){
  const fast=this.keys.has('ArrowUp'), brake=this.keys.has('ArrowDown');
  this.player.x=limit(this.player.x+this.axis('ArrowLeft','ArrowRight')*(fast?210:160)*dt,64,296);
  const speed=(this.index===1?101:75)+(fast?58:0)-(brake?27:0)+this.age*.7;
  this.spawn-=dt;
  if(this.spawn<=0){
   const lane=1+Math.floor(this.random()*3);
   this.objects.push({x:60+lane*60,y:27,type:this.index===2&&this.random()<.54?'gift':
        this.index===1&&this.random()<.28?'gift':'hazard'});
   this.spawn=this.index===3?.46:.64+this.random()*.38;
  }
  for(const o of this.objects){
   o.y+=speed*dt;
   if(Math.abs(o.y-this.player.y)<13&&Math.abs(o.x-this.player.x)<23&&!o.hit){
    o.hit=true;if(o.type==='gift')this.award(150);else this.penalty(80);
   } else if(o.y>188&&!o.hit){o.hit=true;this.award(this.index===2?15:fast?67:44);}
  }
  this.objects=this.objects.filter(o=>!o.hit&&o.y<210);
 }
 crawl(dt){
  this.motion+=dt;
  if(this.motion<(this.index===6?.145:.16)-Math.min(.06,this.age*.001))return;
  this.motion=0;
  let x=this.snake[0][0]+this.direction[0],y=this.snake[0][1]+this.direction[1];
  if(this.index===5){x=(x+22)%22;y=(y+12)%12;}
  const wall=this.index===7&&(x===8||x===15)&&y>2&&y<9&&y!==5;
  if(x<0||x>=22||y<0||y>=12||wall||this.snake.some(t=>t[0]===x&&t[1]===y)){
   this.penalty(75);this.snake=[[8,6],[7,6],[6,6]];this.direction=[1,0];return;
  }
  this.snake.unshift([x,y]);
  if(x===this.food[0]&&y===this.food[1]) {
   if(this.index===6&&this.food[2]){this.penalty(45);this.snake.pop();}
   else this.award(115);
   let trial;
   do{trial=[Math.floor(this.random()*22),Math.floor(this.random()*12),this.index===6&&this.random()<.33];}
   while(this.snake.some(t=>t[0]===trial[0]&&t[1]===trial[1])||
         (this.index===7&&(trial[0]===8||trial[0]===15)&&trial[1]>2&&trial[1]<9&&trial[1]!==5));
   this.food=trial;
  } else this.snake.pop();
 }
 newPiece(){
  const shapes=[[[0,0],[1,0],[2,0],[1,1]],[[0,0],[1,0],[1,1],[2,1]],[[0,0],[0,1],[1,1],[2,1]],[[0,0],[1,0],[0,1],[1,1]],[[0,0],[1,0],[2,0],[3,0]]];
  const type=Math.floor(this.random()*shapes.length);
  const cells=this.index>=10?[[0,0],[0,1],[0,2]]:shapes[type];
  return {x:4,y:0,cells,col:cells.map(()=>this.index>=10?1+Math.floor(this.random()*4):1+type%4)};
 }
 collide(p,x,y){return p.cells.some(([i,j])=>x+i<0||x+i>=10||y+j>=12||(y+j>=0&&this.board[y+j][x+i]));}
 rotate(){
  const p=this.piece;
  if(this.index>=10){p.col.unshift(p.col.pop());return;}
  const rotated=p.cells.map(([x,y])=>[-y,x]);
  const min=Math.min(...rotated.map(([x])=>x));
  const next={...p,cells:rotated.map(([x,y])=>[x-min,y])};
  for(const offset of [0,-1,1,-2,2])
   if(!this.collide(next,p.x+offset,p.y)){next.x+=offset;this.piece=next;break;}
 }
 drop(){
  const p=this.piece;
  if(!this.collide(p,p.x,p.y+1)){p.y++;return;}
  for(let i=0;i<p.cells.length;i++){
   const [x,y]=p.cells[i];if(this.board[p.y+y])this.board[p.y+y][p.x+x]=p.col[i];
  }
  this.award(15);
  if(this.index<10){
   const n=this.board.length;this.board=this.board.filter(row=>row.some(v=>!v));
   const cleared=n-this.board.length;
   for(let i=0;i<cleared;i++)this.board.unshift(Array(10).fill(0));
   if(cleared)this.award(220*cleared);
  } else {
   const erase=new Set();
   for(let y=0;y<12;y++)for(let x=0;x<10;x++)if(this.board[y][x]){
    for(const [a,b] of [[1,0],[0,1],...(this.index===11?[[1,1],[-1,1]]:[])]){
     const n=this.board[y][x];
     if(this.board[y+b]?.[x+a]===n&&this.board[y+2*b]?.[x+2*a]===n)
      for(let j=0;j<3;j++)erase.add((y+j*b)*10+x+j*a);
    }
   }
   for(const i of erase)this.board[Math.floor(i/10)][i%10]=0;
   if(erase.size){
    for(let x=0;x<10;x++){
     const pile=this.board.map(row=>row[x]).filter(Boolean);
     for(let y=11;y>=0;y--)this.board[y][x]=pile.pop()||0;
    }
    this.award(erase.size*56);
   }
  }
  this.piece=this.newPiece();
  if(this.collide(this.piece,this.piece.x,this.piece.y)){
   this.board=Array.from({length:12},()=>Array(10).fill(0));this.penalty(120);
  }
 }
 shoot(dt){
  this.player.x=limit(this.player.x+this.axis('ArrowLeft','ArrowRight')*202*dt,18,342);
  this.spawn-=dt;this.motion-=dt;
  if(this.spawn<=0){
   this.objects.push({x:18+this.random()*324,y:12,type:'hazard',dx:this.index===13?(this.random()-.5)*70:0});
   this.spawn=this.index===13?.40:.51;
  }
  if(this.motion<=0&&this.keys.has('ArrowUp')){
   this.objects.push({x:this.player.x,y:154,type:'shot'});
   this.motion=this.keys.has('ArrowDown')?.12:.21;
  }
  for(const o of this.objects){
   if(o.type==='shot'){o.y-=250*dt;continue;}
   o.y+=(this.index===13?65:48)*dt;o.x=limit(o.x+o.dx*dt,13,347);
   const shot=this.objects.find(b=>b.type==='shot'&&!b.hit&&Math.abs(b.x-o.x)<11&&Math.abs(b.y-o.y)<10);
   if(shot&&!o.hit){shot.hit=o.hit=true;this.award(105);}
   else if(o.y>174&&!o.hit){o.hit=true;this.penalty(65);}
  }
  this.objects=this.objects.filter(o=>!o.hit&&o.y>0);
 }
 rescue(dt){
  this.player.x=limit(this.player.x+this.axis('ArrowLeft','ArrowRight')*142*dt,12,348);
  this.player.y=limit(this.player.y+this.axis('ArrowUp','ArrowDown')*118*dt,18,181);
  this.spawn-=dt;
  if(this.spawn<=0){
   this.objects.push({x:15+this.random()*330,y:8,type:this.random()<.55?'gift':'hazard'});
   this.spawn=.28+this.random()*.24;
  }
  for(const o of this.objects){
   o.y+=dt*(this.index===15?63:44);
   if(this.index===15&&o.type==='gift'&&Math.abs(o.x-this.player.x)<57)o.x+=(this.player.x-o.x)*dt*3;
   if(Math.hypot(o.x-this.player.x,o.y-this.player.y)<14){
    o.hit=true;if(o.type==='gift')this.award(100);else this.penalty(83);
   }
  }
  this.objects=this.objects.filter(o=>!o.hit&&o.y<207);
 }
 paddle(dt){
  this.player.x=limit(this.player.x+this.axis('ArrowLeft','ArrowRight')*230*dt,30,330);
  const b=this.ball;b.x+=b.vx*dt;b.y+=b.vy*dt;
  if(b.x<6||b.x>354){b.x=limit(b.x,6,354);b.vx*=-1;}
  if(b.y<8){b.y=8;b.vy=Math.abs(b.vy);if(this.index===16)this.award(40);}
  if(b.vy>0&&b.y>=157&&b.y<171&&Math.abs(b.x-this.player.x)<31){
   b.vx=limit(b.vx+(b.x-this.player.x)*4,-181,181);b.vy=-Math.abs(b.vy)-3;this.award(64);
  }
  if(this.index===17){
   const brick=this.bricks.find(o=>o.on&&Math.abs(o.x-b.x)<16&&Math.abs(o.y-b.y)<7);
   if(brick){brick.on=false;b.vy*=-1;this.award(80);}
   if(this.bricks.every(o=>!o.on))this.bricks.forEach(o=>o.on=true);
  }
  if(b.y>202){this.penalty(66);this.ball={x:this.player.x,y:126,vx:92,vy:-100};}
 }
 walk(dx,dy){
  const x=this.tile[0]+dx,y=this.tile[1]+dy;
  if(x<0||x>=15||y<0||y>=7||this.maze[y][x])return;
  this.tile=[x,y];
  if(x===this.package[0]&&y===this.package[1]&&!this.carry){
   this.carry=true;this.keysFound++;this.award(105);
  }
  if(x===this.goal[0]&&y===this.goal[1]&&this.carry){
   this.award(this.index===18?220:280);this.carry=false;
   this.package=[1+Math.floor(this.random()*13),this.index===18?0:6];
   this.goal=[this.goal[0]>7?1:13,3];
  }
 }
 draw(ctx,ink){
  const rect=(x,y,w,h,color)=>{ctx.fillStyle=color;ctx.fillRect(Math.round(x),Math.round(y),Math.round(w),Math.round(h));};
  const line=(x,y,x2,y2,color)=>{ctx.strokeStyle=color;ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x2,y2);ctx.stroke();};
  const sprite=(x,y,rows,color,s=3)=>{for(let j=0;j<rows.length;j++)for(let i=0;i<rows[j].length;i++)if(rows[j][i]==='1')rect(x+i*s,y+j*s,s,s,color);};
  rect(0,0,WIDTH,HEIGHT,'#051013');
  if(this.family==='course'){
   const triangle=(x,y,w,h,tint)=>{
    ctx.fillStyle=tint;ctx.beginPath();ctx.moveTo(x-w,y);ctx.lineTo(x,y-h);ctx.lineTo(x+w,y);ctx.fill();
   };
   for(let i=0;i<8;i++){
    const x=12+i*49,h=16+(i*13)%31;
    triangle(x,94,34,h,ink+'42');
    triangle(x,94-h*.67,10,h*.33,ink+'8c');
   }
   rect(0,94,WIDTH,106,ink+'15');
   ctx.fillStyle='#061115';ctx.beginPath();ctx.moveTo(143,94);ctx.lineTo(217,94);
   ctx.lineTo(354,200);ctx.lineTo(6,200);ctx.fill();
   for(const [x,bottom] of [[143,6],[217,354]])line(x,94,bottom,201,ink);
   for(let i=0;i<8;i++){
    const t=((i/8+this.age*.65)%1)**1.8;
    const y=95+t*111,distance=14+t*43;
    rect(179-distance,y,1+t*3,2+t*9,ink);
    rect(179+distance,y,1+t*3,2+t*9,ink);
    const h=3+t*18;
    for(const dir of [-1,1]){
     const x=180+dir*(47+t*141);
     triangle(x,y,2+t*8,h,ink+'be');rect(x,y,1+t,2+t*5,ink);
    }
   }
   const car=['00111100','01100110','11111111','11011011','11111111','11000011'];
   for(const o of this.objects){
    const depth=limit((o.y-27)/146,0,1),y=93+depth*83,s=1+depth*2.7;
    const x=180+(o.x-180)*(.26+.74*depth);
    sprite(x-4*s,y-4*s,o.type==='gift'?['00100','01110','11111','01110','00100']:car,
      o.type==='gift'?'#ffcd56':ink,s);
   }
   sprite(this.player.x-16,150,car,this.flash?'#ff7369':ink,4);
  }else if(this.family==='snake'){
   if(this.index===7)for(const x of [8,15])for(let y=3;y<9;y++)if(y!==5)rect(15+x*15,11+y*15,13,13,ink+'44');
   this.snake.forEach(([x,y],i)=>rect(15+x*15,11+y*15,13,13,i?ink+'bb':ink));
   const [x,y,bad]=this.food;
   if(bad){line(15+x*15,10+y*15,27+x*15,22+y*15,'#ff8368');line(27+x*15,10+y*15,15+x*15,22+y*15,'#ff8368');}
   else rect(17+x*15,13+y*15,9,9,'#ffcb71');
  }else if(this.family==='blocks'){
   rect(103,7,154,186,ink+'32');rect(105,9,150,182,'#051013');
   const cell=(x,y,n)=>{rect(106+x*15,10+y*15,13,13,colors[n-1]);rect(107+x*15,11+y*15,10,2,'#ffffff90');};
   this.board.forEach((row,y)=>row.forEach((n,x)=>{if(n)cell(x,y,n);}));
   this.piece.cells.forEach(([x,y],i)=>cell(this.piece.x+x,this.piece.y+y,this.piece.col[i]));
  }else if(this.family==='maze'){
   this.maze.forEach((row,y)=>row.forEach((wall,x)=>rect(15+x*22,18+y*23,19,19,wall?ink+'70':ink+'15')));
   if(!this.carry)rect(18+this.package[0]*22,21+this.package[1]*23,12,12,'#ffc252');
   rect(19+this.goal[0]*22,22+this.goal[1]*23,11,11,this.carry?'#85ff83':'#507c59');
   rect(17+this.tile[0]*22,20+this.tile[1]*23,15,15,ink);
  }else{
   for(let i=0;i<33;i++)rect((i*71)%360,(i*101+this.age*12)%200,1,1,ink+'42');
   if(this.family==='paddle'){
    if(this.index===17) for(const b of this.bricks) if(b.on)rect(b.x-14,b.y-5,28,10,colors[Math.floor((b.y-26)/14)%4]);
    rect(this.player.x-29,161,58,7,ink);rect(this.ball.x-4,this.ball.y-4,8,8,'#ffc252');
   }else{
    for(const o of this.objects){
     if(o.type==='shot')rect(o.x-1,o.y,3,9,'#ffc252');
     else sprite(o.x-7,o.y,o.type==='gift'?['00100','01110','11111','01110','00100']:
          ['11011','11111','01110','10001'],o.type==='gift'?'#ffc252':'#ff7474');
    }
    sprite(this.player.x-8,this.player.y-7,['00100','01110','11111','10101'],ink,4);
   }
  }
 }
}
if(typeof module!=='undefined')module.exports={Cartridge,catalog};
