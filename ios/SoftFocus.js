// The study draws the editor. The Audio Unit supplies the patch and plays MIDI.
const factory = sounds.map(tone => ({
 ...tone,
 id: 'factory.' + tone.name.toLowerCase().replaceAll(' ', '-'),
 mods: [0, 0, 0, 0]
}))
const presetMessage = (preset, data = {}) => IPlugSendMsg({preset, ...data})
let session = {id: factory[0].id, name: factory[0].name, baseline: [...original, 0, 0, 0, 0]}
let library = {user: [], favorites: [], recent: []}
let bluetoothMidiAvailable = false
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
 if (bluetoothMidiAvailable) {
  options.push({id:'import-sysex', label:'Import SysEx'})
  if (tone && !tone.detached) options.push({id:'export-sysex', label:'Export Selected SysEx'})
 }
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
 case 'import-sysex': case 'export-sysex':
  if (!bluetoothMidiAvailable) break
  dialog?.close()
  if (action === 'import-sysex') presetMessage(action)
  else sendTone(action, selected)
  break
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
let monitorMode = null, subscribed = -1, monitorData = [], panelSource = false
let envelopePlot = null
let graphHandles = []

function envelopeHandles(left, top, width, height, x, y, widths) {
 if (subscribed !== 0) return
 for (let i = 0; i < 4; ++i) {
  const stage = i === 3 ? 4 : i
  const before = widths.slice(0, stage).reduce((a, b) => a + b, 0)
  const after = widths.slice(stage + 1).reduce((a, b) => a + b, 0)
  graphHandles.push({x:left+x[i+1], y:top+y[i+1], width, height, before, after,
                     stageWidth:widths[stage], ids:i === 3 ? [32] : [26+2*i, 27+2*i]})
 }
}

function filterHandle(x, y, width, height) {
 if (subscribed === 1) graphHandles.push({x, y, width, height, ids:[16,17]})
}

function graphHandleAt(x, y) {
 let closest = 21, match = null
 for (const handle of graphHandles) {
  const distance = Math.hypot(x-handle.x, y-handle.y)
  if (distance >= closest) continue
  closest = distance
  match = handle
 }
 return match
}

function dragGraph({handle, x, y, values}, pointerX, pointerY) {
 const dx = (pointerX-x)/handle.width, dy = (pointerY-y)/handle.height
 let next
 if (handle.ids[0] === 16) next = [values[0]+dx*127*289/259, values[1]-dy*93/.19]
 else {
  const {before, after, stageWidth} = handle
  const release = handle.ids[0] === 32
  const start = (before + (release ? 0 : stageWidth))/(before+after+stageWidth)
  const position = Math.max(.0001, Math.min(.9999, start + dx))
  const width = release ? before/position-before : position*after/(1-position)-before
  next = [values[0]+width-stageWidth, values[1]-dy*127]
 }
 for (const [i, id] of handle.ids.entries()) {
  const value = Math.round(Math.max(0, Math.min(127, next[i])))
  if (value === p[id]) continue
  p[id] = value
  active = id
  send(2, id, value)
 }
 paint()
}

// Keep the exact vertices of the visible graph, including preset thumbnails.
function followEnvelope(left, top, x, y, small) {
 if (subscribed !== (small ? 3 : 0)) return false
 envelopePlot = {left, top, x, y, small}
 return true
}
let graphExpanded = false

function graphSizeButton(x, y) {
 pos(x, y)
 path(graphExpanded ? 'M-10 -3H-4V-9M4 -9V-3H10M-10 3H-4V9M4 9V3H10'
                    : 'M-10 -3V-9H-4M4 -9H10V-3M-10 3V9H-4M4 9H10V3', C, 1.8)
 end()
 hit(x-22, y-22, 44, 44, 'graph-size', 0)
}

function panelGraphButton() {
 if (monitorMode === null) return
 const y = editor ? 83 : 74
 if (tab === 2) drawMonitorOverlay()
 if (tab === 2 || tab === 4) {
  graphSizeButton(tab === 2 ? 149 : 191, y)
 } else if (tab === 3) {
  graphSizeButton(editor ? 520 : 562, y)
 }
}

function fullGraph() {
 hits = []
 start(874, 402, 3, 'Alpha Juno · Full screen graph')
 group('full-graph')
 if (tab === 0) softFocusPlay()
 else {
  txt(65, 39, {2:'Filter', 3:'Chorus', 4:'Envelope'}[tab], 21, 1, C)
  line(65, 56, 809, 56, fine)
  graphSizeButton(788, 32)
  if (tab === 2) {
   response(p[16], ...monitorBounds())
   drawMonitorOverlay()
  }
  if (tab === 3) {
   if (!p[10]) add('<g opacity=".4">')
   chorusGraphic(66, 79, 742, 280)
   if (!p[10]) end()
  }
  if (tab === 4) graph(66, 79, 742, 258)
 }
 end()
 add('</svg>')
 return s
}

function monitorBounds() {
 if (graphExpanded) return [66, 79, 742, 258]
 if (tab === 2) return editor ? [66, 135, 289, 202] : [66, 95, 289, 93]
 return monitorMode === 1 ? [514, 135, 289, 202] : [509, 135, 299, 202]
}

function softFocusPlay() {
 if (monitorMode === null) return false
 group('play-monitor')
 const left = graphExpanded ? 65 : 508, top = graphExpanded ? 8 : 58
 const step = (764-left)/3
 ;['Envelope', 'Filter', 'Scope'].forEach((label, i) => {
  const x = left + i * step
  mid(x + step/2, top+31, label, graphExpanded ? 16 : 13, 1, i === monitorMode ? C : M)
  line(x, top+48, x+step, top+48, i === monitorMode ? accent : fine, i === monitorMode ? 3 : 1)
  hit(x, top, step, 50, 'monitor', i)
 })
 graphSizeButton(788, top+24)
 const [x, y, w, h] = monitorBounds()
 if (monitorMode === 0) graph(x, y, w, h)
 else if (monitorMode === 1) response(Math.max(0, Math.min(127, p[16] + offsets[0])), x, y, w, h)
 else {
  for (let i = 0; i <= 16; ++i) line(x+i*w/16, y, x+i*w/16, y+h, light, .65)
  for (let i = 0; i <= 4; ++i) line(x, y+i*h/4, x+w, y+i*h/4, i===2 ? fine : light, .75)
  mid(x+w/2, y+h+21, '12 ms', 12, 1, M)
 }
 if (monitorMode !== 0) drawMonitorOverlay()
 end()
 return true
}

function drawMonitorOverlay() {
 group('monitor-overlay')
 add(monitorOverlay())
 end()
}

function monitorOverlay() {
 if (!monitorData.length) return ''
 if (subscribed === 0 || subscribed === 3) {
  if (!envelopePlot) return ''
  const {left, top, x, y, small} = envelopePlot
  return monitorData.map(([i, progress, index, count]) => {
   const dx = x[i+1] - x[i], dy = y[i+1] - y[i]
   const length = Math.hypot(dx, dy)
   const spacing = count > 1 && length ? Math.min(small ? 6/length : 8/length, 1/(count-1)) : 0
   const span = spacing * (count-1)
   const t = Math.max(0, Math.min(1-span, progress - span/2)) + index*spacing
   const cx = left + x[i] + dx*t, cy = top + y[i] + dy*t
   const radius = small ? 3.3 : count === 1 ? 6 : 4.3
   return `<circle cx="${cx}" cy="${cy}" r="${radius}" fill="${accent}" stroke="${bg}" stroke-width="1.7"/>`
  }).join('')
 }
 const [left, top, width, height] = monitorBounds()
 const fft = subscribed === 1
 const d = monitorData.map((v,i) => (i ? 'L' : 'M') +
  (left + width*i/(monitorData.length-1)).toFixed(1) + ' ' +
  (top + height*(1-v/1000)).toFixed(1)).join('')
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
  if (browsing || compact || expanded) graphExpanded = false
  const visible = !compact && !browsing && !expanded && menu < 0 && monitorMode !== null
  const audition = monitorMode !== null && browsing && !compact && !browseKeys &&
                   !picker && !confirmLoad && selected >= 0 && playing === selected
  const panel = audition || (visible && (tab === 2 || tab === 4))
  let next = -1
  if (audition) next = 3
  else if (panel) next = tab === 4 ? 0 : 1
  else if (visible && editor && tab === 0) next = monitorMode
  if (next !== subscribed || panelSource !== panel) {
   if (next !== subscribed) monitorData = []
   subscribed = next
   panelSource = panel
   // 0 stops updates, 1 selects a PLAY source, 2 follows an independent graph.
   send(6, Math.max(0, next), panel ? 2 : Number(next >= 0))
  }
  envelopePlot = null
  graphHandles = []
  surface.innerHTML = graphExpanded ? fullGraph() : render()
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
 for (const [pointer, gesture] of gestures)
  if (gesture.handle) finishGesture(pointer)
 if (hit.action === 'bluetooth-midi') {
  releaseAll()
  send(7)
  return
 }
 if (hit.action === 'graph-size') {
  for (const pointer of gestures.keys()) finishGesture(pointer)
  graphExpanded = !graphExpanded
  paint()
  return
 }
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
 const handle = hit?.action === 'graph-size' ? null : graphHandleAt(x, y)
 const editing = editedParams()
 if (handle) {
  if ([...gestures.values()].some(g => g.handle) || handle.ids.some(id => editing.has(id))) return
  surface.setPointerCapture(event.pointerId)
  gestures.set(event.pointerId, {handle, x, y, values:handle.ids.map(id => p[id])})
  for (const id of handle.ids) send(1, id)
 } else if (hit?.action === 'slide' || hit?.action === 'horizontal') {
  const id = parameterId(hit)
  if (editing.has(id)) return
  surface.setPointerCapture(event.pointerId)
  gestures.set(event.pointerId, {hit, id})
  send(1, id)
  setFader(hit, x, y)
 } else if (hit) operate(hit)
 else if (!graphExpanded) {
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
 if (gesture.handle) dragGraph(gesture, x, y)
 else if (gesture.hit) setFader(gesture.hit, x, y)
 else moveKey(event.pointerId, noteAt(x, y))
})

function finishGesture(pointer) {
 const gesture = gestures.get(pointer)
 if (!gesture) return
 gestures.delete(pointer)
 if (gesture.handle) for (const id of gesture.handle.ids) send(3, id)
 else if (gesture.hit) send(3, gesture.id)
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

function editedParams() {
 return new Set([...gestures.values()].flatMap(g => g.handle ? g.handle.ids : g.hit ? [g.id] : []))
}
window.softFocusPatch = values => {
 const editing = editedParams()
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
window.softFocusPresentation = ([narrow, open, mode = 0, midiAvailable = false]) => {
 bluetoothMidiAvailable = midiAvailable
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
 graphExpanded = false
 if (browsing) stopPreview()
 releaseAll()
}
paint()
send(0)
