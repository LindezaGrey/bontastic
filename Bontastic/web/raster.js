export const sweeps={
  density:[4,19,3,31],
  heatTime:[80,160,20,255],
  heatDots:[7,15,2,15],
  heatInterval:[20,80,20,255]
}

export function calibrationTarget(label,flip) {
  const page=document.createElement('canvas')
  page.width=384
  page.height=156
  const ctx=page.getContext('2d')
  ctx.fillStyle='white'
  ctx.fillRect(0,0,page.width,page.height)
  if(flip) {
    ctx.translate(page.width,page.height)
    ctx.rotate(Math.PI)
  }
  ctx.fillStyle='black'
  ctx.font='bold 18px Hack'
  ctx.fillText(label,8,24)
  ctx.translate(0,36)
  for(let x=0;x<384;x++) if(x%12<=Math.floor(x/32)) ctx.fillRect(x,0,1,32)
  ctx.fillRect(0,36,384,12)
  ctx.fillRect(0,52,384,1)
  ctx.fillRect(0,55,384,2)
  for(const x of [96,192,288]) ctx.fillRect(x,60,1,36)
  for(const x of [120,216]) ctx.fillRect(x,60,2,36)
  return page
}

export function rasterPackets(page,allowBlank=false) {
  const packets=[]
  let ink=false
  const ctx=page.getContext('2d')
  for(let y=0;y<page.height;y+=9) {
    const rows=Math.min(9,page.height-y)
    const pixels=ctx.getImageData(0,y,384,rows).data
    const packet=new Uint8Array(8+48*rows)
    packet.set([0x1d,0x76,0x30,0,48,0,rows,0])
    for(let i=0;i<pixels.length;i+=4) {
      if(pixels[i+3]>=128 && pixels[i]<128) {
        packet[8+(i>>5)]|=128>>((i>>2)&7)
        ink=true
      }
    }
    packets.push(packet)
  }
  if(!ink && !allowBlank) throw Error('The receipt is blank.')
  return packets
}
