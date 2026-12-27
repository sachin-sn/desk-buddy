#pragma once
// /pages: uploads the web editor (littlefs.bin) over WiFi. It is part of the firmware, so it still works when
// the pages on the buddy are old, broken or missing.
#include <pgmspace.h>

static const char PAGES_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Buddy - update web pages</title>
<style>
body{font-family:system-ui,sans-serif;background:#0f1216;color:#e8eaed;max-width:28rem;margin:0 auto;padding:24px}
input,button,progress{width:100%;margin:8px 0;font:inherit}
button{padding:12px;border:0;border-radius:8px;background:#00d1ff;color:#000}
a{color:#00d1ff}
</style></head><body>
<h2>Update the web pages</h2>
<p>Choose <code>littlefs.bin</code> (built with <code>pio run -t buildfs</code>, or from the CI build).</p>
<p>This replaces everything in the buddy's file storage, <b>including the saved photo</b>. Settings and shortcuts stay.</p>
<input id="f" type="file" accept=".bin">
<progress id="p" value="0" max="100" hidden></progress>
<button id="go">Upload and install</button>
<p id="msg"></p>
<p><a href="/">Back to the editor</a></p>
<script>
const $=i=>document.getElementById(i);
$('go').onclick=async()=>{
  const f=$('f').files[0];
  if(!f)return $('msg').textContent='Choose littlefs.bin first.';
  const head=await f.slice(8,16).text();
  if(head!=='littlefs')return $('msg').textContent='That is not a littlefs.bin image.';
  const x=new XMLHttpRequest(),d=new FormData();
  d.append('pages',f,f.name);
  x.open('POST','/update/pages');
  x.setRequestHeader('X-Buddy','1');
  $('p').hidden=false;$('go').disabled=true;$('msg').textContent='Uploading. Keep the buddy powered.';
  x.upload.onprogress=e=>{if(e.lengthComputable)$('p').value=e.loaded/e.total*100};
  x.onload=()=>{
    $('go').disabled=false;
    let m='HTTP '+x.status;try{m=JSON.parse(x.responseText).error||m}catch(_){}
    $('msg').textContent=x.status===200?'Installed. The buddy is restarting; open the editor in about 20 seconds.':'Failed: '+m;
  };
  x.onerror=()=>{$('go').disabled=false;$('msg').textContent='Connection lost. Try again.'};
  x.send(d);
};
</script></body></html>)HTML";
