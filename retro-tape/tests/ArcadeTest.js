'use strict';
const assert=require('node:assert/strict');
const {Cartridge,catalog}=require('../ui/games.js');
const arrows=['ArrowUp','ArrowLeft','ArrowDown','ArrowRight'];
const screen={fillRect(){},beginPath(){},moveTo(){},lineTo(){},stroke(){},fill(){}};
assert.equal(catalog.length,20);
assert.equal(new Set(catalog.map(([name])=>name)).size,20);
for(let index=0;index<catalog.length;index++){
    for(const duration of [15,30,60]){
        const game=new Cartridge(index,duration);
        for(let ticks=0;ticks<=duration*20+1;ticks++){
            if(ticks%7===0){
                game.keys.clear();
                game.input(arrows[Math.floor(ticks/7)%4],true);
            }
            game.tick(.05);
        }
        game.draw(screen,'#a0ff66');
        assert.equal(game.left,0,catalog[index][0]);
        assert(game.score>=0&&Number.isFinite(game.score),catalog[index][0]);
    }
    const inf=new Cartridge(index,0);
    for(let ticks=0;ticks<400;ticks++)inf.tick(.05);
    assert.equal(inf.infinite,true);
    assert.equal(inf.left,Infinity);
    assert(inf.age>=19.9&&Number.isFinite(inf.score),catalog[index][0]);
}
for(const index of [18,19]){
    const game=new Cartridge(index,15);
    game.walk(1,0);game.walk(0,-1);
    assert(game.carry, 'Le colis initial doit être accessible');
}
console.log('20 jeux rendus, 60 parties simulées jusqu’à la fin.');
