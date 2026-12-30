'use strict';
// Loopback-only test link. Keep delay outside the renderer so a dropped video
// frame doesn't also add another simulated network round trip.
const {once}=require('node:events');
const {WebSocket,WebSocketServer}=require('../../web/transport/vendor/ws-8.21.0');

async function link(base,rtt) {
  const url=new URL('/online/v1',base);
  if(url.hostname!=='127.0.0.1' && url.hostname!=='localhost')throw Error('Local test only');
  const origin=url.origin;
  url.protocol='ws:';
  const gateway=new WebSocketServer({host:'127.0.0.1',port:0,perMessageDeflate:false,
    verifyClient:({origin:from})=>from===origin});
  await once(gateway,'listening');
  gateway.on('connection',client=>{
    const server=new WebSocket(url,{origin});
    const queued=[];
    const pipe=(source,target)=>{
      let deadline=0,available=0;
      function schedule(fn,size=0) {
        const now=performance.now();
        const {latency,rate}=typeof rtt==='function'?rtt(source===server):{latency:rtt/2};
        available=Math.max(available,now)+(rate?size*1000/rate:0);
        deadline=Math.max(deadline,available+latency);
        setTimeout(fn,Math.ceil(deadline-now));
      }
      source.on('message',data=>schedule(()=>{
        const text=data.toString();
        if(target.readyState===WebSocket.CONNECTING)queued.push(text);
        else if(target.readyState===WebSocket.OPEN)target.send(text);
      },data.length));
      source.on('close',()=>schedule(()=>target.close()));
      source.on('error',()=>target.terminate());
    };
    server.on('open',()=>{for(const packet of queued)server.send(packet);});
    pipe(server,client);
    pipe(client,server);
  });
  return {url:'ws://127.0.0.1:'+gateway.address().port,close(){
    for(const socket of gateway.clients)socket.terminate();
    gateway.close();
  }};
}
module.exports={link};
