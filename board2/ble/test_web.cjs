const {readFileSync}=require("node:fs"),vm=require("node:vm"),assert=require("node:assert/strict");
const script=readFileSync(__dirname+"/web/index.html","utf8").split("<script>")[1].split("</script>")[0];
const elements={},doc={body:{},getElementById(id){return elements[id]??={addEventListener(e,fn){this.invoke=fn}}}};
let connected=false, data, bad=false;
const char={async writeValueWithResponse(v){data=v},async readValue(){return new DataView(bad?new ArrayBuffer(12):data.buffer)}};
const gatt={get connected(){return connected},disconnect(){connected=false},async connect(){connected=true;return this},async getPrimaryService(s){assert.equal(s,0xff00);return this},async getCharacteristic(c){assert([0xff01,0xff02].includes(c));return char}};
const ctx={navigator:{bluetooth:{async requestDevice(o){assert.equal(o.filters[0].name,"HM42-CLOCK");return {gatt}}}},window:{isSecureContext:true},document:doc,setInterval(){},setTimeout(f){f()}};
vm.runInNewContext(script,ctx);
(async()=>{
 assert.deepEqual(Array.from(vm.runInNewContext("packet(new Date(2028,1,29,23,59,58))",ctx)),[145,236,7,1,29,23,59,58,2,0,0,0]);
 await elements.go.invoke();assert.equal(doc.body.className,'ok');assert(!connected);
 bad=true;await elements.go.invoke();assert.equal(doc.body.className,'err');assert(!connected);
 ctx.navigator.bluetooth.requestDevice=async opts=>{
    assert.deepEqual(Array.from(opts.optionalServices),[0xff00]);
    assert.equal(opts.filters[0].services,undefined);
    return {gatt:{connected:false,async connect(){return this},async getPrimaryService(){throw Object.assign(new Error('service'),{name:'NotFoundError'})}}};
 };
 await elements.go.invoke();
 assert.match(elements.state.textContent,/未找到校时服务/);
 assert.match(elements.reason.textContent,/查找校时服务/);
 ctx.navigator.bluetooth.requestDevice=async()=>{throw Object.assign(new Error('chooser'),{name:"NotFoundError"})};
 await elements.go.invoke();
 assert.match(elements.state.textContent,/附近的设备/);
 assert.equal(elements.diag.hidden,false);
 assert.match(elements.reason.textContent,/选择设备.*NotFoundError.*chooser/);
 assert.equal(elements.go.disabled,false);
 assert.equal(elements.action.textContent,"重新连接");
 console.log("PASS leap day, verified acknowledgement, incorrect acknowledgement, disconnect, cancelled chooser");
})().catch(e=>{console.error(e);process.exitCode=1});
