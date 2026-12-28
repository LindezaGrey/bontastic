import * as T from './vendor/three.js'

const radius=58
const bend=radius*Math.PI/2
export const mmPerDot=52/384

function section(image) {
  const length=image.height*mmPerDot
  const rows=Math.max(2,Math.min(96,Math.ceil(length/1.5)))
  const geom=new T.PlaneGeometry(56,length,1,rows)
  const map=new T.CanvasTexture(image)
  map.colorSpace=T.SRGBColorSpace
  map.anisotropy=8
  const paper=new T.Mesh(geom,new T.MeshStandardMaterial({map,side:T.DoubleSide,roughness:.88,color:0xfffdf5}))
  paper.userData.action='print'
  const {position,normal,uv}=geom.attributes
  paper.place=(offset,margin=0)=>{
    const start=Math.max(margin,offset)
    const end=offset+length
    paper.visible=end>margin
    if(!paper.visible) return
    const curved=Math.max(0,Math.min(bend,end)-start)
    const steps=curved && end>bend ? rows-1 : rows
    for(let i=0;i<=rows;i++) {
      const d=i===rows ? end : start+(curved||end-start)*i/steps
      const angle=Math.min(d/radius,Math.PI/2)
      const y=58-radius*Math.sin(angle)
      const z=43.6+radius*(1-Math.cos(angle))+Math.max(0,d-bend)
      const v=1-(d-offset)/length
      for(let j=0;j<2;j++) {
        const index=i*2+j
        position.setXYZ(index,j?28:-28,y,z)
        normal.setXYZ(index,0,Math.sin(angle),Math.cos(angle))
        uv.setXY(index,j?1.038:-.038,v)
      }
    }
    position.needsUpdate=normal.needsUpdate=uv.needsUpdate=true
    geom.computeBoundingSphere()
  }
  paper.length=length
  return paper
}

export function paperRoll() {
  const group=new T.Group()
  let length=0, motion, leader
  function empty() {
    for(const piece of group.children) {
      piece.material.map.dispose()
      piece.material.dispose()
      piece.geometry.dispose()
    }
    group.clear()
    leader=null
    group.position.y=0
    group.position.z=0
    length=0
  }
  function place(advance) {
    let edge=advance
    for(const piece of group.children) {
      if(piece===leader) continue
      edge-=piece.length
      piece.place(edge+leader.length,leader.length)
    }
  }
  function finish() {
    if(motion?.cut) empty()
    else place(length)
    motion=null
  }
  function add(image,duration) {
    finish()
    if(!leader) {
      const margin=document.createElement('canvas')
      margin.width=1
      margin.height=40
      const ctx=margin.getContext('2d')
      ctx.fillStyle='white'
      ctx.fillRect(0,0,1,margin.height)
      leader=section(margin)
      leader.place(0)
      group.add(leader)
    }
    const piece=section(image)
    group.add(piece)
    const from=length
    length+=piece.length
    if(duration) {
      motion={start:performance.now(),duration,from}
      place(from)
    } else place(length)
  }
  function cut(duration) {
    finish()
    if(duration) {
      length=0
      motion={start:performance.now(),duration,cut:true}
    }
    else empty()
  }
  function update(now) {
    if(!motion) return false
    const t=Math.max(0,Math.min(1,(now-motion.start)/motion.duration))
    if(t===1) finish()
    else if(motion.cut) {
      group.position.z=80*t*t
      group.position.y=-20*t*t
      for(const {material} of group.children) {
        material.transparent=true
        material.opacity=1-t*t
      }
    } else place(motion.from+(length-motion.from)*t)
    return true
  }
  return {group,add,cut,update,get length(){return length}}
}
