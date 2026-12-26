// Original pixel icons for the second screen. Rebuild with node draw.mjs.
import { writeFileSync } from 'node:fs'
const K='362d46', W='ffffff'
const [S,D,A,Y,R,G,B,C,P,N,F,L] = [
 '362d46 5b517b 8884ac c9d1f6 ffffff',
 '49263e 884058 dd7451 ffa26e ffe19c',
 '5d2f29 af5728 e89339 faba51 ffdf89',
 '884058 d75841 ff9c27 ffec2c ffffff',
 '661839 ab2045 ec3553 ff6672 ffa499',
 '0d473e 138552 4dc051 99e343 e1ff8a',
 '193776 2362c8 2a98fd 56ccff b9f4ff',
 '125269 128d9c 22d2ce 7effe2 d0fff8',
 '40205d 7133a1 c359ed ef9fff ffcefb',
 '57273b a14b47 d68c6e fabe91 ffe2b7',
 '611755 9f2271 e53991 ff79c9 ffc1df',
 '473029 a7785b d5ae80 f6d8ab fff2cf'
].map(x=>x.split(' '))
let g = new Map, width=24, height=24
function d(c,x,y){if(x>=0 && x<width && y>=0 && y<height)g.set(y*width+x,c)}
function r(c,x,y,w=1,h=1){for(let j=y;j<y+h;j++)for(let i=x;i<x+w;i++)d(c,i,j)}
function e(c,x,y,w,h=w){for(let j=-h;j<=h;j++)for(let i=-w;i<=w;i++)if(i*i/(w+.35)**2+j*j/(h+.35)**2<=1)d(c,x+i,y+j)}
function l(c,...pts){let [x,y]=pts;for(let i=2;i<pts.length;i+=2){const [a,b]=pts.slice(i,i+2),n=Math.max(Math.abs(x-a),Math.abs(y-b));for(let j=0;j<=n;j++)d(c,Math.round(x+(a-x)*j/n),Math.round(y+(b-y)*j/n));x=a;y=b}}
function p(c,...v){for(let y=0;y<height;y++){const xs=[];for(let i=0;i<v.length;i+=2){const a=v[i],b=v[i+1],u=v[(i+2)%v.length],w=v[(i+3)%v.length];if((b>y)!=(w>y))xs.push(Math.round(a+(y-b)*(u-a)/(w-b)))}xs.sort((a,b)=>a-b);for(let i=0;i<xs.length;i+=2)r(c,xs[i],y,xs[i+1]-xs[i]+1)}l(c,...v,...v.slice(0,2))}
function over(fn,c=K){let old=g;g=new Map;fn();let top=g;g=old;for(const t of top.keys()){let x=t%width,y=(t-x)/width;for(let i=0;i<4;i++)d(c,x+[1,-1,0,0][i],y+[0,0,-1,1][i])}for(const [k,v]of top)g.set(k,v)}
function star(x,y,c=W){r(c,x-1,y,3);r(c,x,y-1,1,3)}
function icon(name,fn){g=new Map;if(width==24)over(fn);else fn()
let groups=new Map
for(let y=0;y<height;y++){for(let x=0;x<width;){let c=g.get(y*width+x),a=x++;while(x<width&&g.get(y*width+x)==c)x++;if(c)groups.set(c,(groups.get(c)||'')+'M'+a+' '+y+'h'+(x-a)+'v1H'+a+'z')}}
let svg='<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 '+width+' '+height+'" shape-rendering="crispEdges">'+[...groups].map(([c,path])=>'<path fill="#'+c+'" d="'+path+'"/>').join('')+'</svg>\n';writeFileSync(new URL(name+'.svg',import.meta.url),svg)}
function flame(x,y){p(R[2],x-4,y,x-5,y-3,x-3,y-7,x-2,y-5,x,y-10,x+3,y-6,x+4,y-8,x+4,y-2,x+2,y)
p(Y[2],x-3,y,x-3,y-4,x-2,y-3,x,y-7,x+2,y-4,x+2,y);p(Y[4],x-1,y,x,y-4,x+2,y)}
icon('torch',()=>{r(D[1],10,10,4,12);r(A[3],10,13,2,8);flame(12,12);r(S[1],8,12,8,3);r(S[3],8,12,8)})
for(let [n,c] of [['furnace',S],['forge',D]])icon(n,()=>{r(c[1],8,3,8,8);r(c[2],7,2,10,3);r(c[4],7,2,10);r(c[3],8,6,6)
p(c[1],3,13,8,8,16,8,20,13,20,20,3,20)
for(let i=0;i<4;i++){let x=[7,4,3,3][i];r(c[2],x,9+i*3,23-2*x,2);r(c[3],x,9+i*3,18-2*x);r(c[1],7+(i%2)*4,9+i*3,1,2)}
e(K,12,16,6);r(K,6,16,13,5);flame(12,20)
r(c[3],2,20,20);r(c[2],2,21,20)
if(n==='forge'){r(Y[2],5,6,2,3);r(Y[2],16,6,2,3);r(K,7,18,11);r(K,9,16,1,4);r(K,15,16,1,4)}})
icon('anvil',()=>{p(S[1],2,7,21,7,21,12,17,12,15,14,15,16,19,18,19,20,6,20,6,18,10,16,10,12,6,12)
r(S[2],8,5,13,5);r(S[3],2,6,20,2);r(S[4],8,5,14);l(S[2],10,11,11,15,7,18,17,18);r(S[3],8,18,5);star(17,5)})
function table(){r(D[1],4,13,3,8);r(D[1],17,13,3,8);r(D[3],4,15,1,5);r(D[3],17,15,1,5);r(D[2],7,17,10,2);r(D[1],2,10,20,4);r(A[3],2,10,20,2);r(A[4],2,10,17)}
icon('table',()=>{table();r(D[2],4,5,15,5);r(D[3],3,4,16,2);r(S[3],6,6,4,2);r(A[4],7,8,2,5);r(S[2],15,4,2,5)})
icon('mill',()=>{p(L[3],6,21,9,6,16,6,18,21);r(D[1],10,15,4,7);p(R[2],5,8,12,2,19,8)
for(let [x,y] of [[5,3],[20,3],[5,17],[20,17]])over(()=>{l(A[2],12,10,x,y);r(L[2],x-2,y-1,4,3);r(L[4],x-2,y-1,4);l(L[4],x,y,Math.round((x+12)/2),Math.round((y+10)/2))});e(D[2],12,10,2);d(Y[4],12,10)})
icon('market',()=>{table();r(D[1],3,8,2,12);r(D[1],19,8,2,12);r(K,5,10,14,5);r(A[2],3,16,17,5);r(A[4],3,16,17);e(R[2],8,14,2);e(G[2],12,14,2);e(Y[2],16,14,2)
for(let i=0;i<5;i++){let x=2+i*4,c=i%2?L:R;r(c[1],x,7,4,4);r(c[2],x,5,4,5);r(c[3],x,4,4,4);r(c[4],x,4,4,2)}})
icon('vault',()=>{r(S[1],3,5,18,16);r(S[2],3,3,17,16);r(S[4],3,3,17);r(S[3],3,3,2,16);r(S[0],6,6,12,11);r(S[1],7,7,10,9);r(S[3],4,7,3,2);r(S[3],4,13,3,2);e(Y[2],12,11,4);e(Y[4],12,10,3);e(S[0],12,10,2);r(K,11,11,3,3)})
icon('bank',()=>{r(S[1],4,8,16,11);for(let x of [4,10,16]){r(L[2],x,9,4,10);r(L[4],x,10,2,9)}
r(L[2],2,19,20,3);r(L[4],2,19,20);p(S[2],2,8,12,2,21,8);r(L[3],2,8,20,2);r(L[4],2,8,20);e(Y[2],12,6,3);e(Y[4],12,5,2)})
icon('bridge',()=>{p(B[2],3,17,7,13,16,13,20,17,18,20,5,20);r(B[4],7,18,4);r(B[3],14,17,4);l(D[1],2,9,12,6,21,9)
for(let i=0;i<7;i++){let x=2+i*3,y=10+Math.abs(3-i);r(D[1],x,y,2,4);r(A[3],x,y,2,2)}
for(let x of [2,19]){r(D[2],x,6,3,12);r(A[4],x,6,3,2);r(L[3],x,10,3,2)}})
icon('island',()=>{e(B[2],12,16,10,4);e(C[3],12,15,9,4);e(A[2],12,15,7,3);e(A[4],12,14,7,3);e(G[3],11,13,5,2);r(D[2],10,6,2,8);e(G[1],11,7,6,4);e(G[2],10,6,5,4);e(G[3],9,5,4,3);r(G[4],7,4,3);r(R[2],14,8,2,2)})

width=160;height=64
icon('landscape',()=>{
let seed=241
function rand(n){seed=(seed*16807)%2147483647;return seed%n}
for(let y=0;y<40;y++){let rgb=[57+y*2,139+y*2,232+Math.floor(y/2)];r(rgb.map(a=>a.toString(16).padStart(2,'0')).join(''),0,y,width)}
e('9be8f9',110,19,15);e('fff7bb',110,19,12);e('fffbd9',110,18,11)
for(let [x,y,w]of [[4,17,9],[45,10,5],[89,24,7],[151,16,11],[120,11,4],[22,25,4]]){
for(let i=0;i<6;i++)e('edfcff',x+(i-3)*w,y,w+1,w-Math.abs(i-2))
r('bceafa',x-w*4,y+2,7*w);r('bceafa',x-w*3,y+3,6*w);r('edfcff',x+w*3,y,5)}
for(let [x,y]of [[6,17],[20,25],[51,19],[70,26],[135,21],[149,16],[102,28]]){
p('609dce',x-24,y+22,x,y,x+24,y+22)
p('427eb9',x-3,y+22,x,y,x+24,y+22)
p('bdedff',x-7,y+6,x,y,x+8,y+7,x+2,y+5,x-1,y+8,x-3,y+5)}
for(let i=0;i<160;i+=2)e('2f8096',i,41,4,rand(6)+4)
r('229ec8',0,40,160,24);r('49c8db',0,40,160,7);r('acfaee',0,40,160)
for(let i=0;i<90;i++)r(i%2?'77e8e1':'248dbb',rand(160),41+rand(23),1+rand(8))
function tree(x,y,w){r(D[1],x-1,y-w,3,w);r(D[3],x-1,y-w,1,w)
e('114841',x,y-w-4,w,w);e('148558',x-1,y-w-5,w,w-1);e('56bb35',x-1,y-w-7,w-1,w-2);e('b1e645',x-3,y-w-8,w-3,w-4)
for(let i=0;i<15;i++)r(i%2?G[2]:G[4],x-w+rand(w+3),y-2*w-4+rand(w),2)}
function land(x,y,w){
e('166b9c',x,y+6,w+4,6);e('8af7de',x,y+4,w+2,6)
e(D[1],x,y+3,w,6)
for(let i=-w+2;i<w-2;i+=3)r(i%2?D[2]:D[3],x+i,y,2,7+rand(2))
e(G[1],x,y+1,w,6);e(G[2],x,y,w,6);e('95d839',x-1,y-1,w-1,5)
for(let i=0;i<w;i++)r(i%2?G[4]:G[3],x-w+5+rand(2*w-10),y-4+rand(8),2)}
land(80,46,36);tree(59,45,7);tree(98,43,9);tree(109,46,5)
r(D[2],69,32,19,14);r(L[3],70,33,16,12);r(D[1],76,39,5,7);d(Y[4],79,42);r(D[1],71,38,4,4);r(B[3],72,38,2,3);r(D[1],82,38,4,4);r(B[3],83,38,2,3)
r(S[1],83,25,4,8);r(S[2],82,24,6,2)
p(D[0],65,35,78,22,91,35);p(R[1],65,34,78,21,91,34);p(R[2],66,33,78,21,88,33);l(A[3],67,32,78,21,89,32);l(R[3],70,32,78,24,86,32)
for(let i=0;i<3;i++)r(L[4],76-i,46+i*2,5+2*i)
for(let x of [65,90,94,105]){r(G[1],x,46,1,3);r(x%2?R[2]:Y[3],x-1,46,3,2)}
land(5,57,38);tree(4,51,13);tree(21,54,9);land(157,57,35);tree(142,54,10);tree(157,52,14)
for(let x of [30,39,132,142]){r(G[1],x,55,1,4);r(x%2?R[2]:Y[3],x-1,55,3,2)}
for(let [x,y] of [[61,8],[66,12],[82,9]])l('295377',x-2,y-1,x,y+1,x+2,y-1)
})
