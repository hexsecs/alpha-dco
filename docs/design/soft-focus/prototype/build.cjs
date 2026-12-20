const fs=require('fs')
const js=['base','state','full','act','library','audio','web'].map(file=>fs.readFileSync('prototype/'+file+'.js','utf8')).join('\n')
let css=''
for(let [name,weight,file] of [['Inter',400,'Inter/Inter_400Regular'],['Inter',700,'Inter/Inter_700Bold'],['DM Mono',400,'DM-Mono/DMMono_400Regular']]){
 const url=fs.readFileSync('Fonts/'+file+'.ttf').toString('base64')
 css+='@font-face{font-family:"'+name+'";font-weight:'+weight+';src:url(data:font/ttf;base64,'+url+') format("truetype");}'
}
const ofl=['Inter','DM-Mono'].map(d=>fs.readFileSync('Fonts/'+d+'/OFL.txt','utf8')).join('\n')
const html='<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>Alpha Juno · Preset browser</title><style>'+css+
'html,body{padding:0;margin:0;background:#212320;width:100%;height:100%;overflow:hidden}body{display:grid;place-items:center}#stage{position:relative;width:min(100vw,217.412935vh);width:min(100vw,217.412935dvh);aspect-ratio:874/402;-webkit-touch-callout:none;touch-action:none;user-select:none;-webkit-user-select:none}#surface{position:absolute;inset:0}#search{position:absolute;left:29.5%;top:2.75%;width:14.5%;height:8.45%;box-sizing:border-box;border:none;outline:0;color:#242622;caret-color:#ed4c20;background:transparent;appearance:none;-webkit-appearance:none;padding:0;font-family:Inter,Arial,sans-serif;font-size:16px;font-size:max(16px,1.60cqw);letter-spacing:-.3px}#stage{container-type:inline-size}#search:focus{border-bottom:2px solid #ed4c20}#search::placeholder{color:#555954;font-size:1.6cqw}svg{width:100%;height:100%;display:block;pointer-events:none}text{-webkit-text-size-adjust:none}</style></head><body><div id="stage"><main id="surface" aria-label="Alpha Juno. P opens the preset browser. K toggles keys."></main><input id="search" type="text" inputmode="search" enterkeyhint="search" autocomplete="off" spellcheck="false" autocapitalize="none" placeholder="Search presets" aria-label="Search presets" hidden></div><script>'+js+'</script><!--'+ofl.replaceAll('--','—')+'--></body></html>'
fs.writeFileSync('Alpha-Juno-Presets.html',html)
