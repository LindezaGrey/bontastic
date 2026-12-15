import * as T from './vendor/three.js'
import {paperRoll} from './roll.js'

const V = T.Vector3
const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches
const clamp = x => Math.max(0,Math.min(x,1))
const ease = t => t*t*(3-2*t)

function texture(size,paint) {
  const c=document.createElement('canvas')
  c.width=c.height=size
  paint(c.getContext('2d'))
  const map=new T.CanvasTexture(c)
  map.colorSpace=T.SRGBColorSpace
  return map
}

function floor(scene) {
  const map=texture(2048,c=>{
    c.translate(1024,1024)
    c.scale(4,4)
    c.lineWidth=.2
    c.strokeStyle='#bbe4da38'
    c.beginPath()
    for(let i=-240;i<=240;i+=16) {
      c.moveTo(-256,i); c.lineTo(256,i)
      c.moveTo(i,-256); c.lineTo(i,256)
    }
    c.stroke()
    for(const r of [78,84,108]) {
      c.beginPath()
      c.strokeStyle=r===78?'#c3ffc87a':'#bcfad83d'
      c.arc(0,0,r,0,Math.PI*2)
      c.stroke()
    }
    for(let i=0;i<120;i++) {
      c.rotate(Math.PI/60)
      c.fillStyle=i%10?'#beded792':'#baff74'
      c.fillRect(-.14,84,.28,i%10?1.2:3.5)
    }
    c.globalCompositeOperation='destination-in'
    let shade=c.createRadialGradient(0,0,95,0,0,255)
    shade.addColorStop(0,'black')
    shade.addColorStop(1,'transparent')
    c.fillStyle=shade
    c.fillRect(-256,-256,512,512)
    c.globalCompositeOperation='source-over'
    c.shadowColor='#000'
    c.shadowBlur=58
    c.fillStyle='#020504'
    c.fillRect(-40,-31,80,56)
    c.shadowBlur=18
    c.fillRect(-39,-30,78,56)
  })
  map.anisotropy=8
  const grid=new T.Mesh(new T.PlaneGeometry(512,512),new T.MeshBasicMaterial({map,transparent:true,depthWrite:false,toneMapped:false}))
  grid.rotation.x=-Math.PI/2
  grid.position.y=-1.2
  scene.add(grid)
  return grid
}

export async function createScene(el,onAction,onPose) {
  const renderer=new T.WebGLRenderer({antialias:true,alpha:true})
  const canvas=renderer.domElement
  el.prepend(canvas)
  renderer.toneMappingExposure=.85
  renderer.toneMapping=T.ACESFilmicToneMapping
  const scene=new T.Scene(), camera=new T.PerspectiveCamera(29,1,1,2400)
  const controls=new T.OrbitControls(camera,canvas)
  controls.enablePan=false
  controls.enableDamping=true
  controls.dampingFactor=.12
  controls.maxPolarAngle=Math.PI*.49
  controls.minPolarAngle=.06
  const model=(await new T.GLTFLoader().setMeshoptDecoder(T.MeshoptDecoder).loadAsync('assets/bt02.glb')).scene
  scene.add(model)
  const pmrem=new T.PMREMGenerator(renderer)
  const room=new T.RoomEnvironment()
  scene.environment=pmrem.fromScene(room,.035).texture
  scene.environmentIntensity=.58
  pmrem.dispose()
  room.dispose()
  function light(color,power,x,y,z) {
    const lamp=new T.DirectionalLight(color,power)
    lamp.position.set(x,y,z)
    scene.add(lamp)
  }
  light(0xfff5e4,2,-4,7,5)
  light(0xc3deff,.74,5,1,2)
  light(0xbaffb4,3.8,1,4,-6)
  const grid=floor(scene)
  const parts=model.children.map(obj=>{
    const action=obj.name==='AtomS3'?'mesh':obj.name==='Feed'?'feed':obj.name==='Printer'?'print':obj.name.endsWith('LED')?'status':'settings'
    obj.traverse(child=>{
      child.userData.action=action
      if(action==='status' && child.material) child.material=child.material.clone()
    })
    return {obj,origin:obj.position.clone(),offset:new V(...obj.userData.spread)}
  })
  const roll=paperRoll()
  const paper=new T.Group()
  paper.add(roll.group)
  const display=new T.Mesh(new T.PlaneGeometry(15,15),new T.MeshBasicMaterial({toneMapped:false}))
  display.rotation.x=-Math.PI/2
  display.userData.action='mesh'
  scene.add(paper,display)
  const tags=[...el.querySelectorAll('.tag')].map(btn=>({btn,point:new V(...btn.dataset.point.split(',').map(Number))}))
  let dirty=true, amount=0, motion, width,height, open=false, framing
  const assembled=new V(.70,.58,1).normalize()
  const separated=new V(1.7,.87,1).normalize()
  function pose(a,paperLength=roll.length) {
    amount=a
    for(const {obj,origin,offset} of parts) {
      const f=offset.y>0 ? a*(1.5-.5*a) : offset.x ? a*a : a
      obj.position.copy(origin).addScaledVector(offset,f)
    }
    display.position.set(-16,99.15+177*a*(1.5-.5*a),-1.59)
    paper.position.z=122*a
    grid.material.opacity=1-a*.84
    const portrait=Math.min(1,camera.aspect)
    const extra=Math.min(345,Math.max(0,paperLength-61))
    const distance=(height<650?366:350)+extra*1.67
    const radius=distance/Math.min(1,portrait*1.04)*(1-a)+915/Math.min(1,camera.aspect*.83)*a
    controls.target.set(0,40+59*a,7-42*a+extra*.45*(1-a))
    controls.minDistance=Math.min(190+245*a,radius*.48)
    controls.maxDistance=Math.max(radius*2.25,4*roll.length/camera.aspect)
    camera.position.copy(assembled).lerp(separated,a)
    camera.position.y+=.23*Math.sin(a*Math.PI)
    camera.position.normalize().multiplyScalar(radius).add(controls.target)
    camera.far=Math.max(2400,controls.maxDistance*2)
    camera.updateProjectionMatrix()
    controls.update()
    dirty=true
  }
  function resize() {
    width=el.clientWidth
    height=el.clientHeight
    camera.aspect=width/height
    camera.updateProjectionMatrix()
    renderer.setPixelRatio(Math.min(devicePixelRatio,1.8))
    renderer.setSize(width,height)
    pose(amount)
  }
  new ResizeObserver(resize).observe(el)
  resize()
  function move(to,duration) {
    framing=null
    open=!!to
    controls.enabled=false
    motion={from:amount,to,start:performance.now(),duration:reduced?0:duration}
    onPose(open,true)
    if(!motion.duration) finish()
  }
  function finish() {
    pose(+open)
    motion=null
    controls.enabled=true
    onPose(open,false)
  }
  function replay() {
    pose(1)
    move(0,3600)
  }
  const ray=new T.Raycaster()
  let down
  canvas.addEventListener('pointerdown',e=>down=[e.clientX,e.clientY])
  canvas.addEventListener('click',e=>{
    if(!down || motion || Math.hypot(e.clientX-down[0],e.clientY-down[1])>5) return
    const bounds=canvas.getBoundingClientRect()
    ray.setFromCamera(new T.Vector2((e.clientX-bounds.left)/width*2-1,1-(e.clientY-bounds.top)/height*2),camera)
    const hit=ray.intersectObjects([model,display,...roll.group.children.filter(p=>p.visible)])[0]
    if(hit) onAction(hit.object.userData.action)
  })
  function render(now) {
    if(motion) {
      const {start,duration,from,to}=motion
      const t=clamp((now-start)/duration)
      if(t===1) finish()
      else pose(from+(to-from)*ease(t))
    }
    if(roll.update(now)) dirty=true
    if(framing) {
      const t=clamp((now-framing.start)/framing.duration)
      pose(amount,framing.from+(roll.length-framing.from)*ease(t))
      if(t===1) framing=null
    }
    if(controls.update() || dirty) {
      renderer.render(scene,camera)
      const visible=!motion && !open && camera.position.z>90 && camera.position.x>15 && camera.position.y<270
      for(const {btn,point} of tags) {
        if(btn.dataset.paper) {
          const angle=Math.min(.55,roll.length/105)
          point.set(-23,58-58*Math.sin(angle),43.6+58*(1-Math.cos(angle)))
        }
        const p=point.clone().project(camera)
        btn.hidden=(!roll.length && btn.dataset.paper) || !visible || Math.abs(p.x)>.57 || Math.abs(p.y)>.78
        btn.style.left=(1+p.x)*width/2+'px'
        btn.style.top=(1-p.y)*height/2+'px'
      }
      dirty=false
    }
    requestAnimationFrame(render)
  }
  controls.addEventListener('start',()=>framing=null)
  controls.addEventListener('change',()=>dirty=true)
  requestAnimationFrame(render)
  return {
    replay,finish,
    start(){if(!reduced) replay()},
    toggle(){move(+!open,1400)},
    reset(){framing=null;pose(+open)},
    zoom(factor){framing=null;camera.position.sub(controls.target).multiplyScalar(factor).add(controls.target); controls.update()},
    output(image,duration=0) {
      const from=roll.length
      if(!image) duration=450
      if(reduced) duration=0
      if(image) roll.add(image,duration)
      else roll.cut(duration)
      framing=duration ? {from,duration,start:performance.now()} : null
      pose(amount,duration?from:roll.length)
    },
    status(error,mesh,live,protocol){
      display.material.map?.dispose()
      display.material.map=texture(256,c=>{
        c.fillStyle='#0a161c'
        c.fillRect(0,0,256,256)
        c.fillStyle=error?'#ff6045':'#b2ff48'
        c.font='bold 54px Hack'
        c.fillText(error?'PAPER':live?'LIVE':'SIM',16,78)
        c.fillRect(18,103,220,4)
        c.fillStyle='white'
        c.font='bold 38px Hack'
        c.fillText(protocol.toUpperCase(),18,162,220)
        c.fillText(mesh?'ONLINE':'OFFLINE',18,213)
      })
      display.material.needsUpdate=true
      for(const {obj} of parts) if(obj.name.endsWith('LED')) obj.traverse(m=>{
        if(!m.material) return
        const power=obj.name.startsWith('Power')
        m.material.color.set(power?0xc1ff7f:error?0xff4433:0x353838)
        m.material.emissive.set(power?0x63ff13:error?0xff1000:0)
      })
      dirty=true
    }
  }
}
