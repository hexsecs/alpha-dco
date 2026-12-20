// The study draws the editor. The Audio Unit supplies the patch and plays MIDI.
const factory = sounds.map(tone => ({
 ...tone,
 id: 'factory.' + tone.name.toLowerCase().replaceAll(' ', '-'),
 mods: [0, 0, 0, 0]
}))
const presetMessage = (preset, data = {}) => IPlugSendMsg({preset, ...data})
let session = {id: factory[0].id, name: factory[0].name, baseline: [...original, 0, 0, 0, 0]}
let library = {user: [], favorites: [], recent: []}
let compact = false, lastCompactList = '', auditionTimer = null, dialogAction = ''
const byId = id => document.getElementById(id)
const search = byId('search'), compactBrowser = byId('compact-browser')
const compactSearch = byId('compact-search'), compactList = byId('compact-list')
const bankSelect = byId('compact-bank'), typeSelect = byId('compact-type')
const dialog = byId('preset-dialog'), form = byId('preset-form'), nameField = byId('preset-name')
groups.push('User bank')
factory.forEach((tone, index) => { sounds[index] = tone })
nameSize = text => text === 'Soft Focus' ? 20 : Math.min(19, 180 / Math.max(1, text.length))
dirty = () => [...p, ...offsets].some((value, index) => value !== session.baseline[index])
results = (group = collection) => {
 const list = group === 2 ? recent : sounds.map((_, i) => i)
 return list.filter(i => {
  const tone = sounds[i]
  if (!tone || tone.detached || (group === 1 && !stars.has(i))) return false
  if (group === 3 && !tone.code.startsWith('A') || group === 4 && !tone.code.startsWith('B') ||
      group === 5 && !tone.id.startsWith('user.')) return false
  if (kind && tone.type !== types[kind]) return false
  return [tone.name, tone.code, tone.type].join(' ').toLowerCase().includes(query.trim().toLowerCase())
 })
}

function refreshLibrary() {
 const selectedId = sounds[selected]?.id
 sounds.splice(0, sounds.length, ...factory)
 library.user.forEach((row, i) => sounds.push({
  id: row.id, name: row.name, code: 'U' + String(i + 1).padStart(2, '0'),
  type: 'User', desc: 'Saved in your user bank.', patch: row.values.slice(0, 36), mods: row.values.slice(36)
 }))
 loaded = sounds.findIndex(tone => tone.id === session.id)
 if (loaded < 0) {
  loaded = sounds.length
  sounds.push({id:session.id, name:session.name, code:'', type:'Session', desc:'',
               patch:session.baseline.slice(0, 36), mods:session.baseline.slice(36), detached:true})
 } else if (sounds[loaded].name !== session.name) {
  // A session retains the name and tone it loaded even if the library changes.
  sounds.splice(loaded, 0, {...sounds[loaded], name:session.name, detached:true})
 }
 stars = new Set(library.favorites.map(id => sounds.findIndex(tone => !tone.detached && tone.id === id)))
 recent = library.recent.map(id => sounds.findIndex(tone => !tone.detached && tone.id === id)).filter(i => i >= 0)
 fitList(sounds.findIndex(tone => !tone.detached && tone.id === selectedId))
}

function trace(x, y, w, h, index) {
 const working = p, performance = offsets
 p = sounds[index].patch
 offsets = sounds[index].mods
 graph(x, y, w, h, true)
 p = working
 offsets = performance
}

function hideBrowser() {
 browsing = false
 confirmLoad = false
 picker = ''
 if (homeMode) ({editor, expanded, tab, menu} = homeMode)
 homeMode = null
 presetMessage('close')
}

function stopPreview() {
 if (auditionTimer) clearTimeout(auditionTimer)
 auditionTimer = null
 playing = -1
 presetMessage('stop')
}

function sendTone(action, index, note = -1) {
 const tone = sounds[index]
 if (!tone || tone.detached) return
 presetMessage(action, {id:tone.id, name:tone.name, values:[...tone.patch, ...tone.mods], note})
}

function renderCompact() {
 if (!compactList || !compact || !browsing) return
 const items = results()
 const markup = items.map(i => {
  const t = sounds[i]
  return `<article class="${i===selected?'selected':''}"><button data-preset-action="pick" data-id="${i}"><small>${xmlText(t.code)}</small>${xmlText(t.name)}</button><button aria-label="${stars.has(i)?'Remove favorite':'Favorite'}" data-preset-action="star" data-id="${i}">${stars.has(i)?'★':'☆'}</button></article>`
 }).join('') || '<p>No matching presets</p>'
 if (markup !== lastCompactList) { compactList.innerHTML = markup; lastCompactList = markup }
 bankSelect.value = collection
 typeSelect.value = kind
 byId('compact-preview').disabled = selected < 0
 byId('compact-preview').textContent = playing === selected && selected >= 0 ? 'Stop' : 'Preview'
 byId('compact-load').disabled = selected < 0
}

function showDialog(action) {
 if (!dialog) return
 dialogAction = action
 const tone = sounds[selected]
 const userTone = tone?.id.startsWith('user.') && !tone.detached
 const options = [{id:'save', label:'Save As'}]
 if (userTone) options.push({id:'rename', label:'Rename'}, {id:'overwrite', label:'Overwrite'}, {id:'delete', label:'Delete'})
 byId('dialog-title').textContent = ({manage:'Manage presets', save:'Save as', rename:'Rename', overwrite:'Overwrite', delete:'Delete', discard:'Replace your edits?'})[action]
 const menu = byId('preset-menu')
 menu.hidden = action !== 'manage'
 menu.innerHTML = options.map(option => `<button data-preset-action="${option.id}">${option.label}</button>`).join('')
 form.hidden = action === 'manage'
 nameField.hidden = action !== 'save' && action !== 'rename'
 nameField.value = action === 'rename' ? tone.name : ''
 nameField.placeholder = 'Preset name'
 byId('dialog-detail').textContent = action === 'overwrite' ? 'Use the current sound for this preset?' :
  action === 'delete' ? 'Delete this user preset?' : action === 'discard' ? 'Loading another preset will replace the current edits.' : ''
 if (!dialog.open) dialog.showModal()
}

function browseAction(action, i = 0) {
 if (action !== 'preview' && action !== 'star' && playing >= 0) stopPreview()
 switch (action) {
 case 'open': enterBrowser(); presetMessage('open'); break
 case 'cancel': if (picker) picker = ''; else if (confirmLoad) confirmLoad = false; else hideBrowser(); break
 case 'search': search?.focus(); break
 case 'clear': query = ''; fitList(); break
 case 'types': picker = picker ? '' : 'type'; break
 case 'type': picker = ''; kind = i; fitList(); break
 case 'collection': collection = i; fitList(); break
 case 'all': collection = 0; query = ''; kind = 0; fitList(loaded); break
 case 'pick': selected = i; break
 case 'page': {
  const items = results(), index = first + i * perPage()
  if (index >= 0 && index < items.length) fitList(items[index])
  break
 }
 case 'previous': case 'next':
  chooseNext(action === 'previous' ? -1 : 1)
  if (compact) compactList?.querySelector('.selected')?.scrollIntoView({block:'nearest'})
  break
 case 'showkeys': browseKeys = !browseKeys; if (browseKeys && collection > 2) collection = 0; fitList(); break
 case 'star': if (sounds[i]) presetMessage('favorite', {id:sounds[i].id}); break
 case 'preview':
  if (selected < 0) break
  if (playing === selected) stopPreview()
  else {
   if (auditionTimer) clearTimeout(auditionTimer)
   sendTone('audition', selected)
   playing = selected
   auditionTimer = setTimeout(() => { playing = -1; paint() }, 2500)
  }
  break
 case 'load':
  if (selected < 0) break
  if (selected === loaded) { hideBrowser(); break }
  if (dirty()) { if (compact) showDialog('discard'); else confirmLoad = true; break }
  sendTone('select', selected)
  hideBrowser()
  break
 case 'discard': sendTone('select', selected); hideBrowser(); break
 case 'keep': hideBrowser(); break
 case 'manage': case 'save': case 'rename': case 'overwrite': case 'delete': showDialog(action); break
 }
 paint()
}

if (bankSelect) {
 bankSelect.innerHTML = groups.map((name, i) => `<option value="${i}">${name}</option>`).join('')
 typeSelect.innerHTML = [...types, 'User'].map((name, i) => `<option value="${i}">${name}</option>`).join('')
 bankSelect.addEventListener('change', () => browseAction('collection', Number(bankSelect.value)))
 typeSelect.addEventListener('change', () => browseAction('type', Number(typeSelect.value)))
}
types.push('User')
for (const input of [search, compactSearch]) input?.addEventListener('input', () => {
 query = input.value
 fitList()
 paint()
})
document.addEventListener?.('click', event => {
 const button = event.target.closest('[data-preset-action]')
 if (button) browseAction(button.dataset.presetAction, Number(button.dataset.id || 0))
})
byId('preset-cancel')?.addEventListener('click', () => dialog.close())
form?.addEventListener('submit', event => {
 event.preventDefault()
 if (!nameField.hidden && !nameField.value.trim()) { nameField.focus(); return }
 if (dialogAction === 'discard') browseAction('discard')
 else presetMessage(dialogAction, {id:sounds[selected]?.id || '', name:nameField.value.trim()})
 dialog.close()
})

const surface = document.getElementById('surface')
const gestures = new Map()
const sounding = new Set()

editor = false
browsing = false
offsets = [0, 0, 0, 0]
keysDown.clear()
const send = (type, id = 0, value = 0) => IPlugSendMsg({event: [type, id, value]})
const parameterId = hit => hit.id >= 0 ? hit.id : 35 - hit.id
const parameterValue = id => id < 36 ? p[id] : offsets[id - 36]

// The native display tick updates only the overlay, leaving fader gestures intact.
let monitorMode = null, subscribed = -1, monitorData = []
function softFocusPlay() {
 if (monitorMode === null) return false
 group('play-monitor')
 ;['Envelope', 'Filter + FFT', 'Scope'].forEach((label, i) => {
  const x = 508 + i * 100
  mid(x + 50, 89, label, 14, 1, i === monitorMode ? C : M)
  line(x, 106, x + 100, 106, i === monitorMode ? accent : fine, i === monitorMode ? 3 : 1)
  hit(x, 58, 100, 50, 'monitor', i)
 })
 if (monitorMode === 0) {
  graph(509, 135, 299, 202)
  hit(508, 115, 301, 255, 'tab', 4)
 } else if (monitorMode === 1) {
  pos(448, 0)
  response(Math.max(0, Math.min(127, p[16] + offsets[0])))
  end()
  hit(508, 115, 301, 255, 'tab', 2)
 } else {
  for (let i = 0; i <= 16; ++i) line(509+i*299/16, 135, 509+i*299/16, 337, light, .65)
  for (let i = 0; i <= 4; ++i) line(509, 135+i*50.5, 808, 135+i*50.5, i===2 ? fine : light, .75)
  mid(658, 358, '12 ms', 12, 1, M)
 }
 group('monitor-overlay')
 add(monitorOverlay())
 end(); end()
 return true
}

function monitorOverlay() {
 if (monitorMode === 0) {
  const times = softFocusEnvelopeTimes()
  if (!times) return ''
  const x = [0], levels = [0, p[27]/127, p[29]/127, p[31]/127, p[31]/127, 0]
  for (const time of times) x.push(x.at(-1) + time)
  return monitorData.map(([i, progress, index, count]) => {
   const dx = 299 * times[i] / x[5], dy = 202 * (levels[i] - levels[i+1])
   const length = Math.hypot(dx, dy)
   const spacing = count > 1 && length ? Math.min(8/length, 1/(count-1)) : 0
   const span = spacing * (count-1)
   const t = Math.max(0, Math.min(1-span, progress - span/2)) + index*spacing
   const cx = 509 + 299*x[i]/x[5] + dx*t, cy = 337 - levels[i]*202 + dy*t
   return `<circle cx="${cx}" cy="${cy}" r="${count === 1 ? 6 : 4.3}" fill="${accent}" stroke="${bg}" stroke-width="1.7"/>`
  }).join('')
 }
 if (!monitorData.length) return ''
 const fft = monitorMode === 1
 const d = monitorData.map((v,i) => (i ? 'L' : 'M') +
  ((fft ? 514 : 509) + (fft ? 289 : 299)*i/(monitorData.length-1)).toFixed(1) + ' ' +
  (337 - 202*v/1000).toFixed(1)).join('')
 return `<path d="${d}" fill="none" stroke="${fft ? accent : C}" stroke-width="1.6"/>`
}
window.softFocusMonitor = ([mode, data]) => {
 if (mode !== subscribed) return
 monitorData = data
 const overlay = byId('monitor-overlay')
 if (overlay) overlay.innerHTML = monitorOverlay()
}

let pendingPaint = false
function paint() {
 if (pendingPaint) return
 pendingPaint = true
 requestAnimationFrame(() => {
  pendingPaint = false
  surface.innerHTML = render()
  const next = !compact && !browsing && editor && !expanded && tab === 0 && menu < 0 && monitorMode !== null ? monitorMode : -1
  if (next !== subscribed) {
   subscribed = next
   send(6, Math.max(0, next), Number(next >= 0))
  }
  if (search) {
   search.hidden = !browsing || compact || confirmLoad || Boolean(picker)
   if (search.value !== query) search.value = query
  }
  if (compactBrowser) compactBrowser.hidden = !compact || !browsing
  if (compactSearch && compactSearch.value !== query) compactSearch.value = query
  const tools = byId('browse-tools')
  if (tools) tools.hidden = !browsing || compact || confirmLoad || Boolean(picker)
  renderCompact()
 })
}

function point(event) {
 const bounds = surface.getBoundingClientRect()
 return [(event.clientX - bounds.left) * 874 / bounds.width,
         (event.clientY - bounds.top) * 402 / bounds.height]
}

function midiNote(key) {
 const whiteKey = Math.floor(key / 2)
 const scale = [0, 2, 4, 5, 7, 9, 11]
 return 48 + 12 * (octave + Math.floor(whiteKey / 7)) + scale[whiteKey % 7] + key % 2
}

function note(key, on) {
 if (on === sounding.has(key)) return
 if (on) sounding.add(key)
 else sounding.delete(key)
 send(5, midiNote(key), on ? 103 : 0)
 keysDown = new Set(sounding)
 paint()
}

function releaseKeys() {
 for (const key of sounding) note(key, false)
 for (const [pointer, gesture] of gestures)
  if ('key' in gesture) gestures.delete(pointer)
}

function moveKey(pointer, key) {
 const previous = gestures.get(pointer)?.key
 if (previous === key) return
 gestures.set(pointer, {key})
 if (previous >= 0 && !held && ![...gestures.values()].some(g => g.key === previous))
  note(previous, false)
 if (key >= 0) note(key, held ? !sounding.has(key) : true)
}

function setFader(hit, x, y) {
 const id = parameterId(hit)
 const from = parameterValue(id)
 moveFader(hit, x, y)
 const to = parameterValue(id)
 if (from !== to) send(2, id, to)
 paint()
}

function operate(hit) {
 if (hit.action === 'monitor') {
  monitorMode = hit.id
  monitorData = []
  paint()
  return
 }
 if (browsing || hit.action === 'browse') {
  if (hit.action === 'browse') releaseKeys()
  browseAction(hit.action === 'browse' ? 'open' : hit.action, hit.id)
  return
 }
 const old = [...p, ...offsets]
 if (['oct', 'keyboard', 'expand'].includes(hit.action) || (hit.action === 'hold' && held))
  releaseKeys()
 act(hit)
 for (let id = 0; id < old.length; ++id) {
  const value = parameterValue(id)
  if (old[id] !== value) send(4, id, value)
 }
 paint()
}

surface.addEventListener('pointerdown', event => {
 event.preventDefault()
 const [x, y] = point(event)
 const hit = findHit(x, y)
 if (hit?.action === 'slide' || hit?.action === 'horizontal') {
  const id = parameterId(hit)
  if ([...gestures.values()].some(g => g.id === id)) return
  surface.setPointerCapture(event.pointerId)
  gestures.set(event.pointerId, {hit, id})
  send(1, id)
  setFader(hit, x, y)
 } else if (hit) operate(hit)
 else {
  const key = noteAt(x, y)
  if (key < 0) return
  if (browsing) {
   sendTone('audition', selected, midiNote(key))
   return
  }
  surface.setPointerCapture(event.pointerId)
  moveKey(event.pointerId, key)
 }
})

surface.addEventListener('pointermove', event => {
 const gesture = gestures.get(event.pointerId)
 if (!gesture) return
 const [x, y] = point(event)
 if (gesture.hit) setFader(gesture.hit, x, y)
 else moveKey(event.pointerId, noteAt(x, y))
})

function finishGesture(pointer) {
 const gesture = gestures.get(pointer)
 if (!gesture) return
 gestures.delete(pointer)
 if (gesture.hit) send(3, gesture.id)
 else if (gesture.key >= 0 && !held && ![...gestures.values()].some(g => g.key === gesture.key))
  note(gesture.key, false)
}

for (const event of ['pointerup', 'pointercancel', 'lostpointercapture'])
 surface.addEventListener(event, e => finishGesture(e.pointerId))

function releaseAll() {
 for (const pointer of gestures.keys()) finishGesture(pointer)
 releaseKeys()
 held = false
 paint()
}
window.addEventListener('pagehide', releaseAll)
window.addEventListener('blur', releaseAll)

// Use the same normalized paths as the portrait picker after the native bridge loads.
const studyIcon = icon
window.softFocusWaveforms = diagrams => {
 icon = (bank, mode, x, y, width, height, compact = false) => {
  const shape = diagrams[bank]?.[mode]
  if (!shape || (compact && mode === 0 && bank !== 5))
   return studyIcon(bank, mode, x, y, width, height, compact)
  for (const [u, v, endU, endV, dashed] of shape) {
   const d = `M${x + u * width} ${y + v * height}L${x + endU * width} ${y + endV * height}`
   if (dashed) path(d, M, 1, 'none', 'butt', 'stroke-dasharray="2 2"')
   else path(d, C, compact ? 1.4 : 1.85)
  }
 }
 paint()
}

let timing = null
window.softFocusTiming = (times, scales, sustain) => {
 timing = {times, scales, sustain}
 paint()
}
function softFocusEnvelopeTimes() {
 if (!timing) return null
 const scale = timing.scales[offsets[1] + 32]
 const [attack, breakpoint, decay, release] = [26, 28, 30, 32].map((id, stage) => timing.times[stage][p[id]] * scale)
 return [attack, breakpoint, decay, timing.sustain, release]
}
window.softFocusPatch = values => {
 const editing = new Set([...gestures.values()].map(g => g.id))
 values.forEach((value, id) => {
  if (editing.has(id)) return
  if (id < 36) p[id] = value
  else offsets[id - 36] = value
 })
 paint()
}
window.softFocusBank = data => {
 library = data
 refreshLibrary()
 paint()
}
window.softFocusSaved = ([id]) => {
 collection = 5
 query = ''
 kind = 0
 fitList(sounds.findIndex(tone => tone.id === id && !tone.detached))
 paint()
}
window.softFocusSession = data => {
 session = data
 refreshLibrary()
 paint()
}
window.softFocusPresentation = ([narrow, open, mode = 0]) => {
 if (mode !== monitorMode) monitorData = []
 monitorMode = mode
 compact = narrow
 if (open && !browsing) browseAction('open')
 paint()
}
window.softFocusStatus = ([status]) => {
 const output = byId('preset-status')
 if (!output) return
 output.hidden = !status
 output.textContent = status
}
window.softFocusRelease = () => {
 if (browsing) stopPreview()
 releaseAll()
}
paint()
send(0)
