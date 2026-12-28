const {chromium}=require(process.argv[2]||'playwright'),path=require('path'),assert=require('node:assert/strict'),cp=require('child_process')
const dir=path.resolve(__dirname,'../prototypes/MF-01')

async function withLive(fn){
  const br=await chromium.launch({channel:'chrome',headless:true})
  const exe=cp.spawn(path.join(dir,'MF-01.exe'),['--test'],{windowsHide:true})
  const errors=[]
  try{
    const url=await new Promise((ok,no)=>{
      exe.stdout.once('data',s=>ok(s.toString().split(/\s/)[0]))
      exe.once('error',no)
    })
    assert(url.startsWith('http://127.0.0.1:'))
    const p=await br.newPage({viewport:{width:1280,height:640},reducedMotion:'reduce'})
    p.setDefaultTimeout(5000)
    p.on('pageerror',e=>{errors.push(e.message);console.error('PAGEERROR:',e)})
    await p.goto(url)
    await p.click('[data-key=sampleBook]');await p.waitForFunction(()=>page==='home')
    await fn(p)
    assert.deepEqual(errors,[])
  }finally{
    if(exe&&exe.exitCode===null)exe.kill()
    await br.close()
  }
}

;(async()=>{
  // Case 1: Add 15.50 (C++ live preview), focus stability, 3 viewports, Enter submit, continuous 2
  await withLive(async p=>{
    await p.click('[data-key="2"]')
    await p.evaluate(()=>{window.__amtNode=document.querySelector('#entry input[name=amount]')})
    await p.waitForFunction(()=>$('#preview').innerText.includes('74.37')&&$('#preview').innerText.includes('1,041.20'))
    await p.fill('#entry input[name=item]','食堂午饭')
    await p.locator('#entry input[name=amount]').focus()
    await p.locator('#entry input[name=amount]').pressSequentially('15.50',{delay:25})
    await p.waitForFunction(()=>$('#preview').innerText.includes('73.26')&&$('#preview').innerText.includes('1,025.70'))
    const sameNode=await p.evaluate(()=>window.__amtNode===document.querySelector('#entry input[name=amount]')&&document.activeElement===window.__amtNode)
    assert.equal(sameNode,true)
    const pv=await p.innerText('#preview')
    assert(pv.includes('74.37')&&pv.includes('73.26')&&pv.includes('1.11')&&pv.includes('1,025.70')&&pv.includes('174.30')&&pv.includes('14 天'),pv)
    const st=await p.evaluate(()=>({rev:db.rev,dirty,count:all().length,slip:!!slip,lastChange,markHidden:$('#previewMark').hasAttribute('hidden'),markOver:$('#previewMark').classList.contains('over')}))
    assert.deepEqual(st,{rev:1,dirty:false,count:10,slip:false,lastChange:null,markHidden:false,markOver:false})

    for(const [w,h] of [[1280,640],[960,600],[390,844]]){
      await p.setViewportSize({width:w,height:h});await p.waitForTimeout(80)
      const g=await p.evaluate(()=>{
        const box=s=>document.querySelector(s).getBoundingClientRect()
        const o=box('#display'),a=box('#entry .action'),pvB=box('#preview')
        return {w:innerWidth,h:innerHeight,dx:document.documentElement.scrollWidth-innerWidth,ex:el.scrollWidth-el.clientWidth,ey:el.scrollHeight-el.clientHeight,okA:a.bottom<=o.bottom+2,okP:pvB.bottom<=o.bottom+2}
      })
      assert.equal(g.dx,0);assert.equal(g.ex,0);assert.equal(g.ey,0);assert.equal(g.okA,true);assert.equal(g.okP,true)
    }
    await p.setViewportSize({width:1280,height:640})
    await p.locator('#entry input[name=amount]').focus()
    await p.keyboard.press('Enter')
    await p.waitForFunction(()=>page==='receipt')
    await p.keyboard.press('p')
    const post=await p.evaluate(()=>({total:M().total,rem:M().remaining,daily:M().daily,delta:db.delta,rev:db.rev,dirty}))
    assert.deepEqual(post,{total:'174.30',rem:'1025.70',daily:'73.26',delta:'1.11',rev:2,dirty:true})
    await p.keyboard.press('2')
    await p.waitForFunction(()=>page==='form')
    await p.waitForFunction(()=>$('#preview').innerText.includes('73.26')&&$('#preview').innerText.includes('1,025.70'))
    console.log('CASE 1 PASS')
  })

  // Case 2, 3, 4: 100.00 / 1041.20 / 1041.21
  await withLive(async p=>{
    await p.click('[data-key="2"]')
    await p.fill('#entry input[name=amount]','100.00')
    await p.waitForFunction(()=>$('#preview').innerText.includes('941.20')&&$('#preview').innerText.includes('67.22'))
    assert(!(await p.innerText('#preview')).includes('超支'))
    assert(!(await p.getAttribute('#preview','class')).includes('over'))
    console.log('CASE 2 PASS')

    await p.fill('#entry input[name=amount]','1041.20')
    await p.waitForFunction(()=>$('#preview').innerText.includes('预算刚好用完'))
    assert(!(await p.innerText('#preview')).includes('超支'))
    assert((await p.getAttribute('#preview','class')).includes('warn'))
    console.log('CASE 3 PASS')

    await p.fill('#entry input[name=amount]','1041.21')
    await p.waitForFunction(()=>$('#preview').innerText.includes('预计超支 ¥0.01'))
    const pv4=await p.innerText('#preview')
    assert(!pv4.includes('/ 天')&&!pv4.includes('-¥'),pv4)
    assert.equal(await p.evaluate(()=>$('#previewMark').classList.contains('over')),true)
    console.log('CASE 4 PASS (pv4:', pv4.replace(/\n/g,' | '), ')')
  })

  // Case 5: Edit #10 39.90 -> 49.90 + cross-month + future receipt stamp
  await withLive(async p=>{
    await p.click('[data-key="3"]');await p.click('[data-id="10"]')
    await p.waitForFunction(()=>$('#preview').innerText.includes('金额未变化')&&$('#preview').innerText.includes('预记'))
    await p.fill('#entry input[name=amount]','49.90')
    await p.waitForFunction(()=>$('#preview').innerText.includes('168.80')&&$('#preview').innerText.includes('1,031.20')&&$('#preview').innerText.includes('73.65'))
    await p.fill('#entry input[name=date]','2027-01-05')
    await p.waitForFunction(()=>$('#preview').innerText.includes('2027-01')&&$('#preview').innerText.includes('57.90'))
    await p.fill('#entry input[name=date]','2026-12-19')
    await p.waitForFunction(()=>$('#preview').innerText.includes('168.80')&&$('#preview').innerText.includes('73.65'))
    await p.click('#entry .action');await p.waitForFunction(()=>page==='note')
    await p.click('[data-key="paper10"]');await p.keyboard.press('p')
    assert((await p.innerText('.paperStamp')).includes('预记'))
    console.log('CASE 5 PASS')
  })

  // Case 6: Date switch 2027-01 -> 2026-12 + invalid clearing + 80% boundary
  await withLive(async p=>{
    await p.click('[data-key="2"]')
    await p.fill('#entry input[name=amount]','15.50')
    await p.fill('#entry input[name=date]','2027-01-05')
    await p.waitForFunction(()=>$('#preview').innerText.includes('2027-01')&&$('#preview').innerText.includes('未设预算')&&$('#preview').innerText.includes('23.50'))
    await p.fill('#entry input[name=date]','2026-12-18')
    await p.waitForFunction(()=>$('#preview').innerText.includes('73.26')&&$('#preview').innerText.includes('1,025.70'))

    for(const bad of ['15.','0','-5','1.234','100000000','']){
      await p.fill('#entry input[name=amount]',bad)
      await p.waitForFunction(()=>!$('#preview').innerText.includes('1,025.70')&&!$('#preview').innerText.includes('73.26'))
      assert.equal(await p.evaluate(()=>$('#previewMark').hasAttribute('hidden')),true)
    }

    await p.fill('#entry input[name=amount]','801.20')
    await p.waitForFunction(()=>$('#preview').innerText.includes('960.00'))
    assert(!(await p.innerText('#preview')).includes('超80%'))
    await p.fill('#entry input[name=amount]','801.21')
    await p.waitForFunction(()=>$('#preview').innerText.includes('超80%'))
    console.log('CASE 6 PASS')
  })

  // Case 7 + AnsonZhang0129 new features: C++ search (2026-12, 10~20, 食堂), sortByAmount & browse order
  await withLive(async p=>{
    // New C++ search box (defaults to current knob month 2026-12; explicit YYYY-MM switches query month)
    await p.click('[data-key="5"]')
    await p.fill('#search','10~20')
    await p.waitForFunction(()=>$('#rows').innerText.includes('食堂午饭')&&$('#rows').innerText.includes('食堂晚饭')&&!$('#rows').innerText.includes('校园电影')&&!$('#rows').innerText.includes('打印讲义'))
    await p.fill('#search','2026-11')
    await p.waitForFunction(()=>$('#rows').innerText.includes('打印讲义')&&$('#rows').innerText.includes('公交车票')&&!$('#rows').innerText.includes('食堂午饭'))
    console.log('NEW C++ SEARCH PASS')

    // Add + sortByAmount + check browse displays sorted order (not reversed!)
    await p.click('[data-key="2"]')
    await p.fill('#entry input[name=item]','食堂午饭')
    await p.fill('#entry input[name=amount]','15.50')
    await p.click('#entry .action');await p.waitForFunction(()=>page==='receipt')
    await p.click('[data-key="6"]');await p.click('[data-key="sortChain"]')
    await p.waitForFunction(()=>page==='note')
    const sortedIds=await p.evaluate(()=>db.chain.nodes.map(n=>n.id))
    assert.deepEqual(sortedIds,[8,2,6,9,7,11,1,4,5,3,10])
    await p.click('[data-key="1"]')
    const shownDecIds=await p.evaluate(()=>[...document.querySelectorAll('#rows [data-id]')].map(el=>+el.dataset.id))
    assert.deepEqual(shownDecIds,[2,6,11,1,4,5,3,10],'browse after sortChain must show ascending linked-list order')
    console.log('CASE 7 & NEW SORT ORDER PASS')
  })

  console.log('ALL FINAL WINDOWS CHECKS PASSED')
})().catch(e=>{console.error(e);process.exitCode=1})
