export const templates = {
  test: 'Test page', text: 'Plain text', qr: 'QR code', bitmap: 'Bitmap image',
  mesh: 'Meshtastic message', channel: 'MeshCore channel', direct: 'MeshCore direct',
  boot: 'Startup logo', timed: 'Timed QR', info: 'Device info'
}

qrcode.stringToBytes=qrcode.stringToBytesFuncs['UTF-8']
const logo = new Image()
logo.src = 'assets/startup.png'
export const paperReady = Promise.all([logo.decode(),document.fonts.load('36px Jersey'), document.fonts.load('bold 18px Hack'),document.fonts.load('16px Hack')])
const width = 384

function wrapText(text, maxWidth) {
  const lines = []
  for (let line of text.split(/\r?\n/)) {
    while (line.length > maxWidth) {
      let split = line.lastIndexOf(' ', maxWidth)
      if (split < 1) split = maxWidth
      lines.push(line.slice(0,split))
      line = line.slice(split + Number(line[split] === ' '))
    }
    lines.push(line)
  }
  return lines
}

function testPage(ctx) {
  ctx.fillStyle = '#181915'
  ctx.textAlign = 'center'
  ctx.font = '76px Jersey'
  ctx.fillText('Bontastic',192,60)
  ctx.font = 'bold 16px Hack'
  ctx.fillText('BT–02   /   THERMAL PRINTER',192,89)
  ctx.fillRect(0,104,384,3)
  for (let x=0;x<384;x+=3) {
    const ridge = (a,b) => Math.abs(x-a)*b
    const h = Math.min(ridge(82,.68)+56, ridge(164,.73)+8, ridge(250,.91)+27, ridge(319,.6)+61)
    for (let y=0;y<122;y+=3) {
      if (y<h) continue
      const shade = Math.sin(x*.19+y*.1)+Math.cos(x*.071-y*.046)
      if (x<164 && x>105 && y<h+30+12*shade || x>178 && x<250 && y<h+22+10*shade ||
          y>105 || ((x+y)%6===0 && y>h+3) || y<h+4) ctx.fillRect(x,119+y,3,3)
    }
  }
  ctx.beginPath()
  ctx.arc(288,149,20,0,Math.PI*2)
  ctx.fill()
  ctx.font = 'bold 20px Hack'
  ctx.fillText('FROM MESH TO PAPER',192,275)
  ctx.fillRect(0,292,384,2)
  ctx.font = '16px Hack'
  ctx.fillText('58 MM    •    384 DOTS    •    40C3',192,320)
  for (let x=16;x<367;) {
    const n = (x*x % 7)+1
    ctx.fillRect(x,340,n,42)
    x += n + 2 + x%3
  }
}

export function receipt(job, s, image) {
  return render(job,s,image,false)[0]
}

export function printedPages(data) {
  const [kind,lineHeight,font,size,justify,decorations]=data
  const type=({M:'mesh',T:'text',I:'info',L:'boot',C:'timed',Q:'qr',F:'feed'})[String.fromCharCode(kind)]
  if(!type || lineHeight<24 || lineHeight>64) return []
  const payload=data.subarray(6)
  const body=type==='mesh' || type==='text' ? String.fromCharCode(...payload) : new TextDecoder().decode(payload)
  if(type==='feed' && (!Number.isInteger(+body) || +body<1 || +body>50)) return []
  const job={type,body}
  if(type==='mesh') {
    const [sender,suffix,lines]=body.split('\0')
    if(lines===undefined) return []
    Object.assign(job,{sender,suffix,compact:true,body:lines.slice(0,-1)})
  }
  return render(job,{lineHeight,font,size,justify,decorations,contestQR:body},null,true)
}

function render(job,s,image,live) {
  const flipped=s.flip180 || s.decorations&16
  const padding=live?0:12
  const pages=[]
  let lines=[],y=0
  function finish() {
    const paper=document.createElement('canvas')
    paper.width=width
    paper.height=y+2*padding
    const ctx=paper.getContext('2d')
    ctx.fillStyle='white'
    ctx.fillRect(0,0,width,paper.height)
    ctx.fillStyle='#111'
    if(flipped) {
      ctx.translate(width,paper.height)
      ctx.rotate(Math.PI)
    }
    ctx.translate(0,padding)
    for(const draw of lines) draw(ctx)
    pages.push(paper)
    lines=[]
    y=0
  }
  function row(height,paint) {
    if(y+height+2*padding>8192) {
      if(!live) throw Error('Use a shorter message or image.')
      finish()
    }
    const top=y
    if(paint) lines.push(ctx=>paint(ctx,top))
    y+=height
  }
  const dw = s.size===2 || (s.decorations & 8)
  const dh = s.size>0 ? 2 : 1
  const cw = (s.font ? 9 : 12)*(dw ? 2 : 1)
  const align = w => Math.round((width-w)*s.justify/2)
  function text(value, center=false) {
    for (const line of wrapText(value, Math.floor(width/cw))) {
      const h = s.lineHeight*dh
      row(h, (ctx,top)=>{
        const x = center ? (width-cw*line.length)/2 : align(cw*line.length)
        ctx.save()
        ctx.translate(x,top)
        if (s.decorations&2) {
          ctx.fillRect(0,0,line.length*cw,h)
          ctx.fillStyle = 'white'
        }
        if (s.decorations&4) ctx.fillRect(0,h/2,cw*line.length,2)
        ctx.scale(cw/12,dh)
        ctx.font = (s.decorations&1?'bold ':'')+'20px Hack'
        ctx.textBaseline='middle'
        ctx.fillText(line,0,s.lineHeight/2,width*12/cw)
        ctx.restore()
      })
    }
  }
  function qr(value) {
    const code = qrcode(0,live?'L':'M')
    code.addData(value)
    code.make()
    const n=code.getModuleCount()
    const step = Math.min(4,Math.floor(width/(n+8)))
    const x = job.type==='timed' ? (width-n*step)/2 : align((n+8)*step)+4*step
    row((n+8)*step,(ctx,top)=>{
      for(let i=0;i<n;i++) for(let j=0;j<n;j++)
        if(code.isDark(i,j)) ctx.fillRect(x+j*step,top+(i+4)*step,step,step)
    })
  }
  const {type,body,stamp,compact}=job
  const feed=live ? ({mesh:1,text:2,qr:2,timed:2,feed:Number(body)})[type] : 0
  if(feed && flipped) row(feed*s.lineHeight)
  if(type==='test') row(402, testPage)
  if(type==='info') text(live?body:'Manufacturer: Espressif')
  if(type==='text') text(body)
  if(type==='qr' && body) qr(body)
  if(type==='bitmap' && image) row(image.height,(ctx,top)=>ctx.drawImage(image,0,top))
  if(type==='boot' || type==='timed') row(502+2*s.lineHeight,(ctx,top)=>ctx.drawImage(logo,0,top,384,502))
  if(type==='timed') {
    qr(s.contestQR || 'https://meshtastic.org/e/?add=true#CjESILQC2idq9-coIo9Sggdz78UgpetPU2o7-F2ITBLHMOyWGglib250YXN0aWMoATABEg8IATgDQANIAVAbaAHABgE')
    text('Hint for the badge',true)
  }
  if(['mesh','channel','direct'].includes(type)) {
    const channel = type==='channel' && body.match(/^(.{1,32}): /)
    const sender = type==='direct' ? job.contact || 'A1B2C3' : type==='channel' ? channel?.[1] || job.channel || 'Public' : job.sender || '!a1b2c3d4'
    const source=(type==='channel' ? job.channel || 'Public' : type==='mesh' && job.meshChannel || 'direct').slice(0,25)
    const time = stamp?.replace(/^(\d{4})-(\d\d)-(\d\d)[T ](\d\d:\d\d).*/, '$3.$2. $4')
    if(compact) row(s.lineHeight,(ctx,top)=>{
      const suffix=live?' '+job.suffix:' '+time+' '+source
      const tag=' '+(live?job.sender:sender.slice(0,Math.max(1,40-suffix.length)))+' '
      ctx.font='bold 15px Hack'
      const x=align((tag.length+suffix.length)*9)
      ctx.fillRect(x,top,tag.length*9,21)
      ctx.fillText(suffix,x+tag.length*9,top+16,suffix.length*9)
      ctx.fillStyle='#fff'
      ctx.fillText(tag,x,top+16,tag.length*9)
      ctx.fillStyle='#111'
    })
    else text('----------------\nFrom: '+sender+'\nTime: '+stamp.replace('T',' '))
    if(body || !live) text(channel ? body.slice(channel[0].length) : body)
  }
  if(feed && !flipped) row(feed*s.lineHeight)
  if(y || !live) finish()
  return live && flipped ? pages.reverse() : pages
}
