const uuid = id=>'5a1a'+id.toString(16).padStart(4,'0')+'-8f19-4a86-9a9e-7b4f7f9b0002'
const common = {
  paper:0x27,
  heatDots:0x02, heatTime:0x03, heatInterval:0x04, density:0x05, breakTime:0x06,
  lineHeight:0x07, font:0x08, size:0x09, justify:0x0a, decorations:0x0b, feed:0x0c,
  charset:0x0d, codePage:0x0e, printText:0x0f, meshName:0x10, meshPin:0x11,
  meshConnected:0x15, bitmap:0x16, log:0x17, printerStatus:0x18, printerErrorPin:0x19,
  rawPrint:0x1a, uartProbe:0x1e, printerFlush:0x24, flip180:0x25
}
const legacy = {deviceCommand:0x21, printerRxPin:0x12, printerTxPin:0x13, printQr:0x14}
const multiMesh = {
  meshStatus:0x21, meshConnect:0x22, meshScan:0x23, deviceCommand:0x26,
  meshProtocol:0x12, contestMin:0x13, contestQR:0x14,
  printerRxPin:0x1b, printerTxPin:0x1c, printQr:0x1d, mcName:0x1f, mcPin:0x20
}
const strings=['meshName','meshPin','mcName','mcPin','contestQR','log','meshStatus','meshScan','deviceCommand']
const commands=['printText','printQr','bitmap','rawPrint','uartProbe','meshConnect','printerFlush']
const decoder=new TextDecoder(), encoder=new TextEncoder()
export const bytes = value=>encoder.encode(String(value))

function paperReceiver(update) {
  let pending
  return view=>{
    if(view.byteLength<=5) return
    const id=view.getUint8(0), offset=view.getUint16(1,true), size=view.getUint16(3,true)
    if(!offset) pending={id,data:new Uint8Array(size),next:0}
    if(pending?.id!==id || pending.next!==offset || pending.data.length!==size) return
    const part=new Uint8Array(view.buffer,view.byteOffset+5,view.byteLength-5)
    if(offset+part.length>size) return
    pending.data.set(part,offset)
    pending.next+=part.length
    if(pending.next===size) {
      update('paper',pending.data)
      pending=null
    }
  }
}

export function printerLink(update,closed) {
  let device, ports={}, queue=Promise.resolve()
  const cleanups=[]
  function close() {
    for(const fn of cleanups.splice(0)) fn()
    ports={}
    device?.gatt.disconnect()
    device=null
    closed()
  }
  function listen(object,event,fn) {
    object.addEventListener(event,fn)
    cleanups.push(()=>object.removeEventListener(event,fn))
  }
  async function connect() {
    if(!navigator.bluetooth) throw Error('Open this page in Chrome or Edge on HTTPS or localhost to use Bluetooth.')
    device=await navigator.bluetooth.requestDevice({filters:[{services:[uuid(1)]},{namePrefix:'Bontastic'}],optionalServices:[uuid(1)]})
    listen(device,'gattserverdisconnected',close)
    const server=await device.gatt.connect()
    const service=await server.getPrimaryService(uuid(1))
    const all=await service.getCharacteristics()
    const byId=new Map(all.map(c=>[c.uuid,c]))
    const modern=[0x1b,0x1c,0x1d,0x1f,0x20].some(id=>byId.has(uuid(id)))
    const profile=modern ? multiMesh : legacy
    if(!modern && byId.get(uuid(legacy.printQr))?.properties.read)
      throw Error('Incomplete Bluetooth service. Reconnect the printer.')
    const receivePaper=paperReceiver(update)
    for(const [key,id] of Object.entries({...common,...profile})) {
      const c=byId.get(uuid(id))
      if(!c || (key==='deviceCommand' && c.properties.read)) continue
      if(key==='paper' && !c.properties.notify) continue
      ports[key]=c
      if(commands.includes(key)) continue
      function read(view) {
        if(key==='paper') return receivePaper(view)
        const value=decoder.decode(view).replace(/\0/g,'')
        if(strings.includes(key)) update(key,value)
        else if(value!=='' && Number.isFinite(+value)) update(key,+value)
      }
      if(c.properties.read && key!=='log') read(await c.readValue())
      if(c.properties.notify) {
        try {
          listen(c,'characteristicvaluechanged',e=>read(e.target.value))
          await c.startNotifications()
        } catch(e) {
          if(!device?.gatt.connected) throw e
          if(key==='paper') delete ports[key]
          update('log','Notifications unavailable for '+key)
        }
      }
    }
    if(!device?.gatt.connected || !ports.printText) throw Error('Printer service unavailable.')
    return {name:device.name || 'Bontastic', keys:Object.keys(ports)}
  }
  function enqueue(key,fn) {
    const port=ports[key]
    const task=queue.then(()=>{
      if(!port || ports[key]!==port) throw Error('Printer setting unavailable.')
      return fn(port)
    })
    queue=task.catch(()=>{})
    return task
  }
  function read(key) {
    return enqueue(key,async port=>decoder.decode(await port.readValue()))
  }
  function send(key,value,progress) {
    return enqueue(key,async port=>{
      if(key==='bitmap') return bontasticBitmap.sendBitmap(port,value,20,{onProgress:progress})
      const write=data=>port.writeValueWithResponse ? port.writeValueWithResponse(data) : port.writeValue(data)
      if(key==='rawPrint') {
        for(let i=0;i<value.length;i++) {
          await write(value[i])
          progress?.(i+1,value.length)
        }
        return
      }
      await write(value instanceof Uint8Array ? value : bytes(value))
      if(key==='uartProbe') return new Uint8Array((await port.readValue()).buffer)
    })
  }
  return {connect,close,send,read}
}
