import {sweeps,calibrationTarget,rasterPackets} from './raster.js'
import {createScene} from './scene.js'
import {receipt, printedPages, paperReady, templates} from './paper.js'
import {printerLink, bytes} from './bluetooth.js'
import {mmPerDot} from './roll.js'
import {options} from './options.js'

const {createApp,ref,reactive,computed,watch,onMounted}=Vue
const app=createApp({
  setup() {
    const defaults={heatDots:11,heatTime:120,heatInterval:40,density:10,breakTime:2,lineHeight:30,font:0,size:0,justify:0,decorations:0,charset:2,codePage:23,meshName:'',meshPin:'',printerRxPin:6,printerTxPin:7,printerErrorPin:8,meshProtocol:0,mcName:'',mcPin:'',contestMin:0,contestQR:'',flip180:0}
    const s=reactive({...defaults})
    const job=reactive({type:'test',sender:'Peter',channel:'Public',meshChannel:'',contact:'A1B2C3',body:'Hello from the mesh!',compact:true,stamp:new Date(Date.now()-new Date().getTimezoneOffset()*60000).toISOString().slice(0,16)})
    const tabs=[['print','Printer','Test print'],['feed','ArrowDownToLine','Feed'],['settings','SlidersHorizontal','Settings'],['status','Activity','Status']]
    const titles={...Object.fromEntries(tabs.map(([key,,label])=>[key,label])),mesh:'AtomS3 · Mesh',calibrate:'Calibration'}
    const tools=[['ZoomIn','Zoom in','in'],['ZoomOut','Zoom out','out'],['RotateCcw','Reset view','reset'],['Maximize','Full screen','full']]
    const heat=[['density','Density',31],['heatDots','Heating dots',15],['heatTime','Heating time',255],['heatInterval','Heating interval',255],['breakTime','Break time',7]]
    const pins={printerRxPin:'RX',printerTxPin:'TX',printerErrorPin:'DTR / error'}
    const formats={font:['A','B'],size:['Small','Medium','Large'],justify:['Left','Center','Right']}
    const styles=['Bold','Inverse','Strike','Double width','Upside down']
    const panel=ref(''),section=ref('Text'),notice=ref(''),events=ref([]),effects=ref(['dither']),hex=ref('')
    const length=ref(0),lastCut=ref([]),lines=ref(3),busy=ref(false),progress=ref(''),device=ref(''),connecting=ref(false),available=ref(null),initialProtocol=ref(0)
    const ready=ref(false),moving=ref(false),exploded=ref(false),fallback=ref(false)
    const mesh=ref(false),out=ref(false),preview=ref(''),last=ref(''),sample=ref(''),problem=ref('')
    const message=computed(()=>['mesh','channel','direct'].includes(job.type))
    const supports=key=>!available.value || available.value.includes(key)
    const canControl=computed(()=>!!device.value && supports('deviceCommand'))
    const command=ref('')
    const meshStatus=ref(''),nodes=ref([])
    const protocols=['Meshtastic','MeshCore','No mesh link']
    const protocol=computed(()=>protocols[s.meshProtocol] || 'Unknown')
    const restart=computed(()=>!!device.value && !supports('meshConnect') && initialProtocol.value!==s.meshProtocol)
    const networks=computed(()=>supports('mcName') && supports('mcPin') ? {Meshtastic:'mesh',MeshCore:'mc'} : {Meshtastic:'mesh'})
    const validLines=computed(()=>Number.isInteger(lines.value)&&lines.value>=1&&lines.value<=50)
    const states=computed(()=>[
      ['Printer','Printer',out.value?'Paused':busy.value?'Printing':'Ready',out.value?'warning':'ok'],
      ['ScrollText','Paper',out.value?'Empty':'Loaded',out.value?'warning':''],
      ['Radio','Mesh',s.meshProtocol===2?'Disabled':mesh.value?'Online':'Offline',mesh.value?'ok':'muted']
    ])
    let scene, timer, file, image, page, saved, savedStatus, active, generation=0
    function log(label) {
      events.value.unshift({time:new Date().toTimeString().slice(0,8),label})
      events.value.length=Math.min(500,events.value.length)
    }
    function toast(text) {
      log(text)
      notice.value=text
      clearTimeout(timer)
      timer=setTimeout(()=>notice.value='',4200)
    }
    function show(key) {
      if(calibration.running && key==='settings') key='calibrate'
      if(moving.value) scene.finish()
      panel.value=panel.value===key?'':key
    }
    function view(cmd) {
      if(cmd==='full') {
        if(document.fullscreenElement) document.exitFullscreen()
        else document.documentElement.requestFullscreen?.()
      } else if(cmd==='in'||cmd==='out') scene.zoom(cmd==='in' ? .8 : 1.25)
      else scene[cmd]()
    }
    function update(key,value) {
      if(key==='paper') {
        try {
          for(const strip of printedPages(value)) addPaper(strip,Math.min(1800,300+strip.height*3))
        } catch {log('Could not render a printer receipt.')}
      }
      else if(key==='log') log(value.replace(/(MESH_PIN|MC_PIN):.*/gi,'$1 ••••'))
      else if(key==='printerStatus') out.value=!!value
      else if(key==='meshConnected') mesh.value=!!value
      else if(key==='meshScan') {
        try {
          const list=JSON.parse(value)
          nodes.value=list.filter(n=>n.name)
        } catch {nodes.value=[]}
      }
      else if(key==='meshStatus') {
        meshStatus.value=value
        if(!connecting.value && command.value!=='scan' && supports('meshScan') && ['connecting','scan complete','Target not found'].includes(value))
          refreshNodes()
      }
      else if(key==='deviceCommand' && value==='scanned') {
        if(command.value==='scan') command.value=''
        refreshNodes().then(()=>{if(device.value) toast(nodes.value.length+' named radios found.')})
      }
      else if(key==='deviceCommand' && command.value==='disconnect' && value==='disconnected') {
        command.value=''
        mesh.value=false
        toast('Mesh disconnected.')
      }
      else if(key==='deviceCommand' && command.value==='reconnect' && ['connected','failed'].includes(value)) {
        command.value=''
        mesh.value=value==='connected'
        toast(mesh.value?'Mesh reconnected.':'Mesh reconnect failed. Check Status for details.')
      }
      else if(key in s) {
        s[key]=value
        if(active) active[key]=value
      }
    }
    const link=printerLink(update,()=>{
      if(device.value) toast(command.value==='reboot'?'ESP32 disconnected. Connect again after it restarts.':'Disconnected. Simulator active.')
      command.value=''
      meshStatus.value=''
      nodes.value=[]
      Object.assign(s,saved)
      mesh.value=savedStatus.mesh
      out.value=savedStatus.out
      device.value=''
      available.value=null
      active=null
    })
    async function connect() {
      if(device.value) return link.close()
      saved={...s}
      savedStatus={mesh:mesh.value,out:out.value}
      connecting.value=true
      Object.assign(s,defaults)
      mesh.value=out.value=false
      try {
        const {name,keys}=await link.connect()
        device.value=name
        active={...s}
        available.value=keys
        initialProtocol.value=s.meshProtocol
        if(keys.includes('paper')) log('Live paper connected')
        toast('Connected to '+name)
      } catch(e) {
        link.close()
        if(e.name!=='NotFoundError') toast(e.message)
      } finally {connecting.value=false}
    }
    async function refreshNodes() {
      const session=active
      if(!session || !supports('meshScan')) return
      try {
        const value=await link.read('meshScan')
        if(active===session) update('meshScan',value)
      } catch(e) {if(active===session) log(e.message)}
    }
    async function control(action) {
      if(!device.value || busy.value || command.value==='reboot' || command.value===action) return
      if(action==='reboot' && !confirm('Reboot the ESP32? Bluetooth will disconnect.')) return
      command.value=action
      const session=active
      try {
        if(action==='flush') {
          await link.send('printerFlush','1')
          if(active===session) toast('Printer buffer flushed.')
        } else if(action==='probe') {
          const reply=await link.send('uartProbe',new Uint8Array([s.printerRxPin,s.printerTxPin,3,16,4,1]))
          if(active===session) toast(reply.length?'UART reply · '+bontasticBitmap.hexPreview(reply,16):'No UART reply on these pins.')
        } else if(!canControl.value) {
          await link.send('meshConnect',action==='disconnect'?'disconnect':'connect')
        } else {
          await link.send('deviceCommand',action)
          if(active===session && command.value===action && ['reboot','reconnect'].includes(action))
            toast(action==='reboot'?'Reboot requested.':'Mesh reconnect requested.')
          return
        }
        if(active===session) command.value=''
      } catch(e) {
        if(active===session) {
          command.value=''
          toast(e.message)
        }
      }
    }
    watch(command,(action,_,cleanup)=>{
      if(!action) return
      const timeout=setTimeout(()=>{
        command.value=''
        toast('No response from the printer. Check Status.')
      },60000)
      cleanup(()=>clearTimeout(timeout))
    })
    async function change(key) {
      const value=s[key]
      const max=key in pins?40:key==='contestMin'?255:null
      if(max!==null && (!Number.isInteger(value)||value<0||value>max)) {
        s[key]=active?.[key]??defaults[key]
        return toast('Enter a whole number from 0 to '+max+'.')
      }
      const limit=key==='contestQR'?199:key.endsWith('Name')?31:15
      const required=device.value && !['mcName','contestQR'].includes(key)
      if(typeof value==='string' && ((!value && required) || bytes(value).length>limit)) {
        s[key]=active?.[key]??defaults[key]
        return toast('Enter '+(required?1:0)+' to '+limit+' bytes.')
      }
      if(!device.value) return
      const previous=active
      try {
        await link.send(key,value)
        previous[key]=value
        if(active===previous && key==='meshProtocol') log('Saved protocol · '+protocols[value])
      } catch(e) {
        if(active===previous) s[key]=previous[key]
        toast(e.message)
      }
    }
    function selectNode(name,mc) {
      const key=mc?'mcName':'meshName'
      s[key]=name
      change(key)
    }
    function decorate(i) {
      s.decorations^=1<<i
      change('decorations')
    }
    function refresh() {
      problem.value=''
      page=null
      try {
        sample.value=receipt({type:'text',body:'Bontastic 0123'},s).toDataURL()
        if(job.type==='bitmap'?!image:(message.value || ['text','qr'].includes(job.type))&&!job.body.trim()) return
        page=receipt(job,s,image)
      } catch(e) {problem.value=e.message || 'Check the receipt content.'}
      finally { preview.value=page?.toDataURL()||'' }
    }
    function upload(selected) {
      file=selected
      convert()
    }
    async function convert() {
      const current=++generation
      image=null
      hex.value=''
      refresh()
      if(!file) return
      try {
        const data=await bontasticBitmap.encodeBitmapFromFile(file,{effects:effects.value})
        if(current!==generation) return
        image=document.createElement('canvas')
        bontasticBitmap.drawEncodedToCanvas(data,image)
        hex.value=bontasticBitmap.hexPreview(data.bytes,128)
        refresh()
      } catch {toast('Cannot read this image.')}
    }
    const roll=[]
    function blank(height) {
      const strip=document.createElement('canvas')
      strip.width=384
      strip.height=height
      const c=strip.getContext('2d')
      c.fillStyle='white'
      c.fillRect(0,0,384,height)
      return strip
    }
    function paperImages() {
      const pages=[]
      let batch=[],height=0
      function save() {
        const part=blank(height)
        const ctx=part.getContext('2d')
        let y=0
        for(const strip of batch) {
          ctx.drawImage(strip,0,y)
          y+=strip.height
        }
        pages.push(part.toDataURL())
        batch=[]
        height=0
      }
      for(const strip of roll) {
        if(height+strip.height>8192) save()
        batch.push(strip)
        height+=strip.height
      }
      if(height) save()
      return pages
    }
    function addPaper(strip,duration) {
      roll.unshift(strip)
      length.value+=strip.height
      scene?.output(strip,duration)
      if(fallback.value) last.value=paperImages()[0]
    }
    function cutPaper() {
      lastCut.value=paperImages()
      roll.length=0
      length.value=0
      scene?.output(null)
      last.value=''
      show('')
      toast('Virtual receipt cut')
    }
    const millimeters=computed(()=>Math.round(length.value*mmPerDot))
    const rollImages=computed(()=>length.value && panel.value==='feed' ? paperImages() : [])
    const calibration=reactive({key:'density',running:false,stop:false})
    function resetRange() {
      const [from,to,step,max]=sweeps[calibration.key]
      Object.assign(calibration,{from,to,step,max})
    }
    resetRange()
    const sampleCount=computed(()=>{
      const {from,to,step,max}=calibration
      if(![from,to,step].every(Number.isInteger) || from<0 || to>max || from>to || step<1) return 0
      return Math.floor((to-from)/step)+1
    })
    const target=value=>calibrationTarget(calibration.key+' = '+value,s.flip180 || s.decorations&16)
    const targetImage=computed(()=>sampleCount.value ? target(calibration.from).toDataURL() : '')
    const sendRaster=canvas=>link.send('rawPrint',rasterPackets(canvas),(n,total)=>progress.value='Sending '+Math.round(n*100/total)+'%')
    async function calibrate() {
      if(!sampleCount.value || busy.value || out.value) return
      const {key,from,to,step}=calibration
      const session=active
      const live=!!session
      let original, result
      busy.value=calibration.running=true
      calibration.stop=false
      try {
        if(live) {
          const savedValue=await link.read(key)
          if(!/^\d+$/.test(savedValue)) throw Error('Could not read the original setting.')
          original=Number(savedValue)
        }
        for(let v=from;v<=to;v+=step) {
          if(calibration.stop || out.value || active!==session) break
          const page=target(v)
          progress.value=key+' = '+v
          if(live) {
            await link.send(key,v)
            await sendRaster(page)
          }
          addPaper(page,400)
          await new Promise(resolve=>setTimeout(resolve,live?2500:500))
        }
        result=calibration.stop || out.value?'Sweep stopped.':'Sweep complete.'
      } catch(e) {result=e.message}
      finally {
        if(live && Number.isInteger(original)) {
          try {
            if(active!==session) throw Error()
            await link.send(key,original)
            result+=' Original value restored.'
          } catch {result='Check '+key+' on the printer. Original value was '+original+'.'}
        }
        busy.value=calibration.running=false
        toast(result)
      }
    }
    async function printRoll() {
      if(busy.value || out.value || !length.value) return
      busy.value=true
      try {
        const copy=roll.slice()
        const packets=copy.flatMap(strip=>rasterPackets(strip,true))
        if(!packets.some(packet=>packet.subarray(8).some(Boolean))) throw Error('The receipt is blank.')
        await link.send('rawPrint',packets,(n,total)=>progress.value='Sending '+Math.round(n*100/total)+'%')
        for(const strip of copy.reverse()) addPaper(strip,400)
        toast('Virtual receipt sent to printer.')
      } catch(e) {toast(e.message)}
      finally {busy.value=false}
    }
    async function run() {
      const feeding=panel.value==='feed'
      const live=device.value, print=page, type=job.type
      const native=feeding || ((type==='text' || type==='qr' && !s.flip180 && !(s.decorations&16)) && bytes(job.body).length<=509)
      const mirrored=live && supports('paper') && native
      const label=feeding?'Feed '+lines.value+' lines':templates[type]
      busy.value=true
      progress.value='Sending…'
      try {
        const height=feeding?lines.value*s.lineHeight:print.height
        const output=feeding?blank(height):print
        if(live) {
          if(feeding) await link.send('feed',lines.value)
          else if(native)
            await link.send(type==='qr'?'printQr':'printText',job.body)
          else if(supports('rawPrint')) await sendRaster(print)
          else {
            const raster=type==='bitmap'?image:receipt(job,{...s,decorations:s.decorations&15,flip180:0},image)
            const blob=await new Promise(resolve=>raster.toBlob(resolve))
            const data=await bontasticBitmap.encodeBitmapFromFile(blob)
            await link.send('bitmap',data,(n,total)=>progress.value='Sending '+Math.round(n*100/total)+'%')
          }
        }
        show('')
        if(exploded.value) {scene.toggle();scene.finish()}
        if(!mirrored) addPaper(output,feeding?450:1400)
        toast(label+(live?' sent to printer':' simulated'))
        if(!live) await new Promise(resolve=>setTimeout(resolve,feeding?450:1400))
      } catch(e) {toast(e.message)}
      finally {busy.value=false}
    }
    function sync() {scene?.status(out.value,mesh.value,!!device.value,restart.value?'RESTART':protocol.value)}
    watch([out,mesh,device,protocol,restart],sync)
    watch(out,v=>{if(!connecting.value) toast(v?'Load paper to continue.':'Paper loaded')})
    watch(mesh,v=>log(v?'Mesh online':'Mesh offline'))
    watch([()=>s.contestMin,()=>s.contestQR,connecting,device],([minutes,content,pending,live],_,cleanup)=>{
      if(pending || live || !content || bytes(content).length>199 || !Number.isInteger(minutes) || minutes<1 || minutes>255) return
      const timer=setInterval(()=>{
        if(out.value || busy.value || moving.value) return
        addPaper(receipt({type:'timed'},s),1400)
        log('Timed QR simulated')
      },minutes*60000)
      cleanup(()=>clearInterval(timer))
    })
    watch([job,s],refresh)
    addEventListener('keydown',e=>{if(e.key==='Escape') moving.value?scene.finish():show('')})
    onMounted(async()=>{
      await paperReady
      refresh()
      if(page) addPaper(page,0)
      log('Simulator ready')
      if(location.hash==='#simulator') panel.value='print'
      try {
        scene=await createScene(document.querySelector('#stage'),show,(open,motion)=>{exploded.value=open;moving.value=motion})
        ready.value=true
        sync()
        for(const strip of [...roll].reverse()) scene.output(strip)
        if(!panel.value) scene.start()
      } catch(e) {
        console.error(e)
        fallback.value=true
        last.value=paperImages()[0]
      }
    })
    return {s,job,tabs,titles,tools,heat,pins,formats,styles,options,templates,section,panel,notice,events,effects,hex,length,lastCut,lines,busy,progress,device,connecting,supports,canControl,command,control,meshStatus,nodes,selectNode,calibration,calibrate,resetRange,sampleCount,targetImage,printRoll,protocol,restart,ready,moving,exploded,fallback,mesh,out,preview,last,sample,problem,message,networks,validLines,states,show,view,connect,change,decorate,upload,convert,cutPaper,rollImages,millimeters,run}
  }
})
app.component('icon',{props:['name'],template:'<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><use :href="\'assets/icons.svg#\'+name"/></svg>'})
app.mount('#app')
