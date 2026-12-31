// The study draws the editor. The Audio Unit supplies the patch and plays MIDI.
const toneValueCount = 40
// Glide, portamento, modulation sensitivity, tune and transpose belong to the player.
// Patch volume, key shift and detune belong to the sound.
const defaultPerformance = [0, 0, 32, 100, 0, 127, 0, 0]
const soundSettings = [45, 46, 47]
const defaultSetting = id => defaultPerformance[id - toneValueCount]
const soundValues = values => [...values.slice(0, toneValueCount),
 ...soundSettings.map(id => values[id] ?? defaultSetting(id))]
const factory = sounds.map(tone => ({
 ...tone,
 id: 'factory.' + tone.name.toLowerCase().replaceAll(' ', '-'),
 mods: [0, 0, 0, 0, ...defaultPerformance]
}))
const presetMessage = (preset, data = {}) => IPlugSendMsg({preset, ...data})
let session = {id: factory[0].id, name: factory[0].name, baseline: [...original, ...factory[0].mods]}
let library = {user: [], banks: [], favorites: [], recent: []}
let standaloneAvailable = false
let chordAvailable = false, chordState = 0, chordNotes = []
const chordHoldTime = 500
let comparing = false
const compareAvailable = () => chordAvailable && !browsing && (comparing || dirty())
let compact = false, auditionTimer = null, dialogAction = ''
const byId = id => document.getElementById(id)
const wideList = byId('wide-list'), wideCollections = byId('wide-collections')
let rowsDirty = true, revealSelection = true, browserItems = [], activeRows = null
const search = byId('search'), compactBrowser = byId('compact-browser')
const compactSearch = byId('compact-search'), compactList = byId('compact-list')
const compactKeys = byId('compact-keys'), compactKeyToggle = byId('compact-key-toggle')
const bankSelect = byId('compact-bank'), typeSelect = byId('compact-type')
const dialog = byId('preset-dialog'), form = byId('preset-form'), nameField = byId('preset-name')
const factoryCollection = groups.indexOf('Factory')
const userCollection = groups.length
groups.push('All User Presets')
let userBanks = [], dialogTarget = '', deleteIds = [], duplicateSets = []
let browserFilters = {}, pendingPreset = ''
let reportedPresetId = '', reportedPresetCode = ''
const collectionBank = () => userBanks[collection - userCollection - 1]
const bankIndex = id => {
 const index = userBanks.findIndex(bank => bank.id === id)
 return userCollection + index + 1
}
const bankOptions = () => userBanks.map((bank, i) =>
 `<option value="${userCollection + i + 1}">${xmlText(bank.name)}</option>`).join('')
const collectionOptions = () => groups.map((name, i) =>
 `<option value="${i}">${xmlText(name)}</option>`).join('') + bankOptions()
const compactBankOptions = () => {
 if (bankSelect) bankSelect.innerHTML = collectionOptions()
}
const bankRows = id => library.user.filter(row => row.bank === id)
const countPresets = count => `${count} preset${count === 1 ? '' : 's'}`
function restoreBrowserFilters() {
 // Older versions split the factory sounds into Bank A and Bank B.
 const saved = ['Bank A', 'Bank B'].includes(browserFilters.collection) ? 'Factory' : browserFilters.collection
 const group = groups.indexOf(saved)
 collection = group >= 0 ? group : saved ? bankIndex(saved) : 0
 kind = Math.max(0, types.indexOf(browserFilters.type))
 query = typeof browserFilters.query === 'string' ? browserFilters.query : ''
 fitList(loaded)
 revealSelection = true
 rowsDirty = true
}

function rememberBrowserFilters() {
 browserFilters = {collection:collectionBank()?.id || groups[collection], type:types[kind], query}
 revealSelection = true
 rowsDirty = true
 presetMessage('filters', browserFilters)
}

function duplicatePresetGroups(rows) {
 const matches = new Map()
 for (const row of rows) {
  // An MKS-50 patch also sets glide, portamento, modulation sensitivity and a chord.
  const performance = row.performance ? [row.values.slice(40, 43), row.chord] : null
  const key = JSON.stringify([row.bank, row.name, soundValues(row.values), performance])
  if (!matches.has(key)) matches.set(key, [])
  matches.get(key).push(row)
 }
 return [...matches.values()].filter(rows => rows.length > 1)
}
factory.forEach((tone, index) => { sounds[index] = tone })
nameSize = text => text === 'Soft Focus' ? 20 : Math.min(19, 180 / Math.max(1, text.length))
dirty = () => {
 const saved = soundValues(session.baseline)
 return soundValues([...p, ...offsets]).some((value, index) => value !== (saved[index] ?? 0))
}
results = (group = collection) => {
 const list = group === 2 ? recent : sounds.map((_, i) => i)
 return list.filter(i => {
  const tone = sounds[i]
  if (!tone || tone.detached || (group === 1 && !stars.has(i))) return false
  if (group === factoryCollection && !tone.id.startsWith('factory.') ||
      group === userCollection && !tone.id.startsWith('user.') ||
      group > userCollection && tone.bank !== userBanks[group - userCollection - 1]?.id) return false
  if (kind && tone.type !== types[kind]) return false
  return [tone.name, tone.code, tone.type].join(' ').toLowerCase().includes(query.trim().toLowerCase())
 })
}

// Juno numbering: bank 1-8, then sound 1-8. MIDI Program Change reaches these 64 slots.
// Later presets in a larger bank show their position instead.
const slotCode = index => index < 64 ? `${(index >> 3) + 1}${index % 8 + 1}` : `#${index + 1}`

function refreshLibrary() {
 rowsDirty = true
 const selectedId = sounds[selected]?.id
 const selectedBank = collectionBank()?.id
 const populated = new Set(library.user.map(row => row.bank))
 userBanks = [
  {id:'personal', name:'My Presets'},
  ...(populated.has('existing') ? [{id:'existing', name:'Existing Presets'}] : []),
  ...(library.banks || [])
 ]
 if (selectedBank) collection = bankIndex(selectedBank)
 compactBankOptions()
 sounds.splice(0, sounds.length, ...factory)
 const positions = new Map()
 library.user.forEach(row => {
  const position = positions.get(row.bank) ?? 0
  positions.set(row.bank, position + 1)
  sounds.push({
   id: row.id, bank: row.bank, name: row.name, code: slotCode(position),
   type: 'User', desc: userBanks.find(bank => bank.id === row.bank)?.name || '', patch: row.values.slice(0, 36),
   mods: [...row.values.slice(36, toneValueCount),
          ...defaultPerformance.map((value, i) => row.values[toneValueCount + i] ?? value)]
  })
 })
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
 const code = sounds[loaded].code
 if (session.id !== reportedPresetId || code !== reportedPresetCode) {
  reportedPresetId = session.id
  reportedPresetCode = code
  presetMessage('code', {id:session.id, code})
 }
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
 pendingPreset = ''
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

function auditionNote(key) {
 if (playing >= 0) stopPreview()
 sendTone('audition', selected, midiNote(key))
 paint()
}

function renderPresetRows(list) {
 if (!list) return
 if (rowsDirty || list !== activeRows) {
  rowsDirty = false
  activeRows = list
  browserItems = results()
  list.innerHTML = browserItems.map(i => {
   const tone = sounds[i], favorite = stars.has(i)
   const name = xmlText(tone.name), label = name.replaceAll('"', '&quot;')
   return `<article><button class="preset-row" data-preset-action="pick" data-id="${i}"><small>${xmlText(tone.code)}</small><span>${name}</span><small>${xmlText(tone.type)}</small></button><button class="preset-preview" aria-label="Preview ${label}" data-preset-action="preview" data-id="${i}">▶</button><button class="preset-star" aria-label="${favorite ? 'Remove favorite' : 'Favorite'} ${label}" data-preset-action="star" data-id="${i}">${favorite ? '★' : '☆'}</button></article>`
  }).join('') || '<p>No matching presets</p><button class="clear-filters" data-preset-action="all">Clear filters</button>'
 }
 const row = list.children[browserItems.indexOf(selected)]
 const playingRow = list.children[browserItems.indexOf(playing)]
 const previous = list.querySelector('.selected')
 if (previous !== row) {
  previous?.classList.remove('selected')
  row?.classList.add('selected')
 }
 const previousPlaying = list.querySelector('.playing')
 if (previousPlaying !== playingRow) {
  for (const [item, active] of [[previousPlaying, false], [playingRow, true]]) {
   if (!item) continue
   item.classList.toggle('playing', active)
   const button = item.querySelector('.preset-preview')
   const name = sounds[Number(button.dataset.id)].name
   button.textContent = active ? '■' : '▶'
   button.setAttribute('aria-label', (active ? 'Stop previewing ' : 'Preview ') + name)
  }
 }
 if (revealSelection) {
  revealSelection = false
  const top = row?.offsetTop || 0
  const bottom = top + (row?.offsetHeight || 0)
  if (top < list.scrollTop) list.scrollTop = top
  else if (bottom > list.scrollTop + list.clientHeight) list.scrollTop = bottom - list.clientHeight
 }
}

const compactKeyboard = [1, 1, 358, 118, 8]
function renderCompact() {
 if (!compactBrowser || !compact || !browsing) return
 renderPresetRows(compactList)
 bankSelect.value = collection
 typeSelect.value = kind
 compactKeyToggle.textContent = browseKeys ? 'Hide keys' : 'Show keys'
 compactKeyToggle.setAttribute('aria-expanded', String(browseKeys))
 compactKeys.hidden = !browseKeys
 if (browseKeys && compactKeys.dataset.octave !== String(octave)) {
  start(360, 120, 1, 'Audition keyboard')
  keys(...compactKeyboard, true)
  add('</svg>')
  compactKeys.innerHTML = s
  compactKeys.dataset.octave = octave
 }
}

compactKeys?.addEventListener('pointerdown', event => {
 const bounds = compactKeys.getBoundingClientRect()
 const x = (event.clientX - bounds.left) * 360 / bounds.width
 const y = (event.clientY - bounds.top) * 120 / bounds.height
 const key = keyAt(x, y, ...compactKeyboard)
 if (key >= 0) auditionNote(key)
})

function showDialog(action, ids = []) {
 if (!dialog) return
 dialogAction = action
 deleteIds = ids
 const tone = sounds[selected]
 const userTone = tone?.id.startsWith('user.') && !tone.detached
 const folder = collectionBank()
 const imported = folder?.id.startsWith('bank.')
 dialogTarget = action === 'rename-bank' ? folder.id : tone?.id || ''
 const choices = byId('preset-choices'), confirm = byId('preset-confirm')
 const detail = byId('dialog-detail')
 const titles = {
  manage:'Manage presets', banks:'User banks', collections:'Collections', save:'Save as', rename:'Rename preset', overwrite:'Overwrite preset',
  delete:'Delete preset', discard:'Replace your edits?', 'choose-delete':'Select presets to delete',
  'review-duplicates':'Review duplicate presets', 'delete-many':'Delete selected presets?',
  'clear-user':'Clear all user presets?', 'delete-bank':'Delete bank?', 'rename-bank':'Rename bank'
 }
 byId('dialog-title').textContent = action === 'manage' && folder ? folder.name : titles[action]
 const target = byId('preset-target')
 target.hidden = action !== 'manage' || !tone || tone.detached
 target.textContent = target.hidden ? '' : `Selected preset · ${tone.name}`
 const menu = byId('preset-menu')
 menu.hidden = action !== 'manage'
 if (action === 'manage') {
  const options = [{id:'save', label:'Save As'}, {id:'banks', label:'Browse User Banks'}]
  if (standaloneAvailable) {
   options.push({id:'import-sysex', label:'Import SysEx'})
   if (tone && !tone.detached) options.push({id:'export-sysex', label:'Export Preset'})
   if (imported) options.push({id:'export-bank-sysex', label:'Export Bank'})
  }
  if (userTone) options.push({id:'rename', label:'Rename Preset'}, {id:'overwrite', label:'Overwrite Preset'}, {id:'delete', label:'Delete Preset'})
  if (imported) options.push({id:'rename-bank', label:'Rename Bank'}, {id:'delete-bank', label:'Delete Bank'})
  if (library.user.length) options.push({id:'choose-delete', label:'Select Presets'}, {id:'review-duplicates', label:'Review Duplicates'}, {id:'clear-user', label:'Clear All User Presets'})
  menu.innerHTML = options.map(option => `<button data-preset-action="${option.id}">${option.label}</button>`).join('')
 }
 form.hidden = action === 'manage'
 nameField.hidden = !['save', 'rename', 'rename-bank'].includes(action)
 nameField.value = action === 'rename' ? tone.name : action === 'rename-bank' ? folder.name : ''
 nameField.placeholder = action === 'rename-bank' ? 'Bank name' : 'Preset name'
 nameField.setAttribute('aria-label', nameField.placeholder)
 choices.innerHTML = ''
 choices.hidden = true
 confirm.hidden = action === 'manage'
 confirm.disabled = false
 byId('preset-cancel').textContent = action === 'discard' ? 'Keep Editing' : action === 'manage' ? 'Close' : 'Cancel'
 confirm.textContent = 'Confirm'
 detail.textContent = ({
  save:'Saves the current sound in My Presets.',
  overwrite:`Replace “${tone?.name}” with the current sound?`,
  delete:`Delete “${tone?.name}” from your user presets?`,
  discard:`Loading “${tone?.name}” will discard unsaved changes to “${session.name}”.`,
  'delete-many':`Delete ${countPresets(ids.length)}? The current sound stays loaded.`,
  'delete-bank':`Delete “${folder?.name}” and its ${countPresets(ids.length)}? The current sound stays loaded.`,
  'clear-user':`Delete all ${countPresets(ids.length)} from your user library? The current sound stays loaded.`
 })[action] || ''
 if (action === 'discard') confirm.textContent = 'Discard and Load'
 if (['delete', 'delete-many', 'delete-bank', 'clear-user'].includes(action)) confirm.textContent = 'Delete'
 if (action === 'banks' || action === 'collections') {
  const options = action === 'banks' ?
   `<option value="${userCollection}">All User Presets</option>${bankOptions()}` : collectionOptions()
  choices.hidden = false
  choices.innerHTML = `<label for="user-bank">Collection</label><select id="user-bank">${options}</select>`
  byId('user-bank').value = action === 'banks' ? Math.max(collection, userCollection) : collection
  confirm.textContent = 'Open Collection'
 }
 if (action === 'choose-delete') {
  choices.hidden = false
  const rows = collection >= userCollection ? results().map(i => sounds[i]) :
   sounds.filter(tone => tone.bank && !tone.detached)
  choices.innerHTML = rows.map(row => `<label class="preset-choice"><input type="checkbox" value="${row.id}"><span>${xmlText(row.code)} · ${xmlText(row.name)}<small>${xmlText(row.desc)}</small></span></label>`).join('')
  detail.textContent = rows.length ? 'Choose the presets to delete.' : 'This view has no user presets.'
  confirm.textContent = 'Continue'
  confirm.disabled = true
 }
 if (action === 'review-duplicates') {
  duplicateSets = duplicatePresetGroups(library.user)
  const byPreset = new Map(sounds.filter(tone => !tone.detached).map(tone => [tone.id, tone]))
  choices.hidden = !duplicateSets.length
  choices.innerHTML = duplicateSets.map(rows => {
   const suggested = rows.find(row => row.id === session.id) ||
    rows.find(row => library.favorites.includes(row.id)) || rows[0]
   return `<label class="duplicate-choice"><span>${xmlText(rows[0].name)}<small>${xmlText(byPreset.get(rows[0].id)?.desc || '')} · ${rows.length} copies</small></span>
    <select aria-label="Copy of ${xmlText(rows[0].name).replaceAll('"','&quot;')} to keep"><option value="">Keep all copies</option>${rows.map(row => {
     const flags = (row.id === session.id ? ' · Loaded' : '') + (library.favorites.includes(row.id) ? ' · Favorite' : '')
     return `<option value="${row.id}" ${row === suggested ? 'selected' : ''}>Keep ${byPreset.get(row.id)?.code || ''}${flags}</option>`
    }).join('')}</select></label>`
  }).join('')
  detail.textContent = duplicateSets.length ? 'Choose which copy to keep in each bank.' : 'No exact duplicates within a bank.'
  confirm.textContent = 'Continue'
  confirm.hidden = !duplicateSets.length
 }
 if (!dialog.open) dialog.showModal()
}

function collectionTitle() { return collectionBank()?.name || 'Sounds' }

function openUserCollection(index, prefer = -1) {
 collection = index
 query = ''
 kind = 0
 if (search) search.value = ''
 if (compactSearch) compactSearch.value = ''
 fitList(prefer)
 revealSelection = true
 rowsDirty = true
}

function browseAction(action, i) {
 if (action !== 'preview' && action !== 'star' && playing >= 0) stopPreview()
 switch (action) {
 case 'open': enterBrowser(); browseKeys = false; restoreBrowserFilters(); presetMessage('open'); break
 case 'cancel':
  if (picker) picker = ''
  else if (confirmLoad) { confirmLoad = false; pendingPreset = '' }
  else hideBrowser()
  break
 case 'search': search?.focus(); break
 case 'clear': query = ''; fitList(); rememberBrowserFilters(); break
 case 'types': picker = picker ? '' : 'type'; break
 case 'type': picker = ''; kind = i; fitList(); rememberBrowserFilters(); break
 case 'collection':
  if (!compact && i === userCollection) showDialog('banks')
  else { collection = i; fitList(); rememberBrowserFilters() }
  break
 case 'all': collection = 0; query = ''; kind = 0; fitList(loaded); rememberBrowserFilters(); break
 case 'showkeys': browseKeys = !browseKeys; revealSelection = true; fitList(); break
 case 'star': if (sounds[i]) presetMessage('favorite', {id:sounds[i].id}); break
 case 'preview':
  if (Number.isInteger(i)) selected = i
  if (selected < 0 || !sounds[selected] || sounds[selected].detached) break
  if (playing === selected) stopPreview()
  else {
   if (auditionTimer) clearTimeout(auditionTimer)
   sendTone('audition', selected)
   playing = selected
   auditionTimer = setTimeout(() => { playing = -1; paint() }, 2500)
  }
  break
 case 'pick': {
  const tone = sounds[i]
  if (!tone || tone.detached) break
  selected = i
  if (dirty()) {
   pendingPreset = tone.id
   confirmLoad = true
   showDialog('discard')
   break
  }
  if (i !== loaded) sendTone('select', i)
  hideBrowser()
  break
 }
 case 'discard': {
  const index = sounds.findIndex(tone => tone.id === pendingPreset && !tone.detached)
  if (index >= 0) { sendTone('select', index); hideBrowser() }
  else { pendingPreset = ''; confirmLoad = false }
  break
 }
 case 'keep': hideBrowser(); break
 case 'import-sysex': case 'export-sysex': case 'export-bank-sysex':
  if (!standaloneAvailable) break
  dialog?.close()
  if (action === 'import-sysex') presetMessage(action)
  else if (action === 'export-bank-sysex') presetMessage(action, {id:collectionBank()?.id || ''})
  else sendTone(action, selected)
  break
 case 'delete-bank': showDialog(action, bankRows(collectionBank()?.id).map(row => row.id)); break
 case 'clear-user': showDialog(action, library.user.map(row => row.id)); break
 case 'manage': case 'save': case 'rename': case 'overwrite': case 'delete':
 case 'banks': case 'collections': case 'rename-bank': case 'choose-delete': case 'review-duplicates':
  showDialog(action)
  break
 }
 paint()
}

if (bankSelect) {
 compactBankOptions()
 typeSelect.innerHTML = [...types, 'User'].map((name, i) => `<option value="${i}">${name}</option>`).join('')
 bankSelect.addEventListener('change', () => browseAction('collection', Number(bankSelect.value)))
 typeSelect.addEventListener('change', () => browseAction('type', Number(typeSelect.value)))
}
types.push('User')
for (const input of [search, compactSearch]) input?.addEventListener('input', () => {
 query = input.value
 fitList()
 rememberBrowserFilters()
 paint()
})
document.addEventListener?.('click', event => {
 const button = event.target.closest('[data-preset-action]')
 if (button) browseAction(button.dataset.presetAction, button.dataset.id === undefined ? undefined : Number(button.dataset.id))
})
byId('preset-cancel')?.addEventListener('click', () => {
 if (dialogAction === 'discard') browseAction('keep')
 dialog.close()
})
dialog?.addEventListener('cancel', () => {
 if (dialogAction === 'discard') {
  pendingPreset = ''
  confirmLoad = false
  paint()
 }
})
byId('preset-choices')?.addEventListener('change', event => {
 if (dialogAction !== 'choose-delete' && dialogAction !== 'review-duplicates') return
 byId('preset-confirm').disabled = !selectedForDeletion(event.currentTarget).length
})
function selectedForDeletion(choices) {
 if (dialogAction === 'choose-delete')
  return [...choices.querySelectorAll('input:checked')].map(input => input.value)
 return [...choices.querySelectorAll('select')].flatMap((field, i) =>
  field.value ? duplicateSets[i].filter(row => row.id !== field.value).map(row => row.id) : [])
}
form?.addEventListener('submit', event => {
 event.preventDefault()
 if (!nameField.hidden && !nameField.value.trim()) { nameField.focus(); return }
 if (dialogAction === 'choose-delete' || dialogAction === 'review-duplicates') {
  const ids = selectedForDeletion(byId('preset-choices'))
  if (ids.length) showDialog('delete-many', ids)
  return
 }
 if (dialogAction === 'banks' || dialogAction === 'collections') {
  collection = Number(byId('user-bank').value)
  fitList()
  rememberBrowserFilters()
  paint()
 } else if (dialogAction === 'discard') browseAction('discard')
 else if (['delete-many', 'clear-user', 'delete-bank'].includes(dialogAction)) {
  if (deleteIds.length) presetMessage('delete-many', {ids:deleteIds})
 } else presetMessage(dialogAction, {id:dialogTarget, name:nameField.value.trim()})
 dialog.close()
})

const surface = document.getElementById('surface')
const gestures = new Map()
const sounding = new Set()

editor = false
browsing = false
offsets = [0, 0, 0, 0, ...defaultPerformance]
keysDown.clear()
const send = (type, id = 0, value = 0) => IPlugSendMsg({event: [type, id, value]})
const parameterId = hit => hit.id >= 0 ? hit.id : 35 - hit.id
const parameterValue = id => id < 36 ? p[id] : offsets[id - 36]

// The native display tick updates only the overlay, leaving fader gestures intact.
let monitorMode = null, subscribed = -1, monitorData = [], panelSource = false
let envelopePlot = null
let graphHandles = []
let envelopeTimes = {}, envelopeTimeScales = {}
window.softFocusEnvelopeTimes = ([curves, scales]) => {
 envelopeTimes = curves
 envelopeTimeScales = scales
}

const timeGestureId = gesture => gesture.handle?.ids[0] ?? gesture.id

function drawEnvelopeTime(right, top) {
 const gesture = [...gestures.values()].reverse().find(item => envelopeTimes[timeGestureId(item)])
 if (!gesture) return
 const id = timeGestureId(gesture), value = p[id]
 const [name, curve] = envelopeTimes[id]
 const seconds = curve[value] * envelopeTimeScales[offsets[1]]
 const milliseconds = Math.round(seconds * 1000)
 const duration = milliseconds < 1000 ? milliseconds + ' ms' : (Math.round(seconds * 100) / 100).toFixed(2) + ' s'
 group('envelope-time-readout')
 box(right - 136, top, 136, 23, paper, 3, fine)
 num(right - 68, top + 15, name + '  ' + value + ' · ' + duration, 12)
 end()
}

function envelopeHandles(left, top, width, height, x, y, widths) {
 if (subscribed !== 0) return
 for (let i = 0; i < 4; ++i) {
  const stage = i === 3 ? 4 : i
  const before = widths.slice(0, stage).reduce((a, b) => a + b, 0)
  const after = widths.slice(stage + 1).reduce((a, b) => a + b, 0)
  graphHandles.push({x:left+x[i+1], y:top+y[i+1], width, height, before, after,
                     stageWidth:widths[stage], ids:i === 3 ? [32] : [26+2*i, 27+2*i]})
 }
 drawEnvelopeTime(left + width - 4, top + 4)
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

function softFocusGlide(x, y) {
 if (monitorMode === null) return
 const enabled = !!offsets[5]
 box(x, y - 11, 48, 22, enabled ? accent : paper, 3, fine)
 mid(x + 24, y + 4, 'Porta', 11, 1, enabled ? paper : C)
 hit(x, y - 17, 48, 34, 'portamento', 41)
 const spacing = editor ? 81 : 108
 for (const [i, label, labelWidth] of [[0, 'Time', 33], [1, 'Mod Sens', 56]]) {
  const start = x + 56 + i * spacing, left = start + labelWidth
  const span = editor ? (i === 0 ? 24 : 27) : 48
  const value = offsets[i === 0 ? 4 : 6] ?? defaultPerformance[i === 0 ? 0 : 2]
  txt(start, y + 4, label, 11, 1, C)
  line(left, y, left + span, y, fine, 2)
  box(left + span * value / 127 - 3, y - 7, 6, 14, ink, 2)
  num(left + span + 6, y + 4, value, 11, C, 'start')
  hit(start, y - 17, i === 0 ? spacing : labelWidth + span + 20, 34, 'horizontal', i === 0 ? -5 : -7,
      {left, span, min:0, max:127})
 }
 return true
}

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
 start(874, 402, 3, productName() + ' · Full screen graph')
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
   search.hidden = !browsing || compact || (confirmLoad && !dialog) || Boolean(picker)
   if (search.value !== query) search.value = query
  }
  if (compactBrowser) compactBrowser.hidden = !compact || !browsing
  if (compactSearch && compactSearch.value !== query) compactSearch.value = query
  const showWideList = browsing && !compact && !picker && (!confirmLoad || !!dialog)
  if (wideCollections) wideCollections.hidden = !showWideList || !browseKeys
  const tools = byId('browse-tools')
  if (tools) {
   tools.hidden = !showWideList
   tools.classList.toggle('split', browseKeys)
  }
  if (wideList) {
   wideList.hidden = !showWideList
   wideList.classList.toggle('split', browseKeys)
   if (showWideList) renderPresetRows(wideList)
  }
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
 // Carry the keyboard octave so learning can record the untransposed voicing.
 send(5, midiNote(key), on ? 103 + (octave + 4) * 128 : 0)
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
  if (gesture.handle || envelopeTimes[gesture.id]) finishGesture(pointer)
 if (hit.action === 'settings') {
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
 if (hit.action === 'portamento') {
  offsets[5] = Number(!offsets[5])
  send(4, 41, offsets[5])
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
 if (hit.action === 'reset') offsets.push(...defaultPerformance.map((value, i) => old[toneValueCount + i] ?? value))
 if (hit.action === 'tab') send(8, tab)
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
  if (envelopeTimes[handle.ids[0]]) paint()
 } else if (hit?.action === 'slide' || hit?.action === 'horizontal') {
  const id = parameterId(hit)
  if (editing.has(id)) return
  surface.setPointerCapture(event.pointerId)
  gestures.set(event.pointerId, {hit, id})
  send(1, id)
  setFader(hit, x, y)
 } else if (hit?.action === 'chord') {
  surface.setPointerCapture(event.pointerId)
  const press = {chord:true}
  // While learning, any press remains a tap that cancels.
  if (chordState !== 3) press.timer = setTimeout(() => {
   press.learned = true
   send(9, 1)
  }, chordHoldTime)
  gestures.set(event.pointerId, press)
 } else if (hit?.action === 'compare') {
  if (comparing) return
  surface.setPointerCapture(event.pointerId)
  gestures.set(event.pointerId, {compare:true})
  comparing = true
  send(10, 0, 1)
  paint()
 } else if (hit) operate(hit)
 else if (!graphExpanded) {
  const key = noteAt(x, y)
  if (key < 0) return
  if (browsing) {
   auditionNote(key)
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
 else if ('key' in gesture) moveKey(event.pointerId, noteAt(x, y))
})

function finishGesture(pointer) {
 const gesture = gestures.get(pointer)
 if (!gesture) return
 gestures.delete(pointer)
 if (gesture.chord) clearTimeout(gesture.timer)
 else if (gesture.compare) {
  comparing = false
  send(10)
  paint()
 }
 else if (gesture.handle) for (const id of gesture.handle.ids) send(3, id)
 else if (gesture.hit) send(3, gesture.id)
 else if (gesture.key >= 0 && !held && ![...gestures.values()].some(g => g.key === gesture.key))
  note(gesture.key, false)
 if (envelopeTimes[timeGestureId(gesture)]) paint()
}

surface.addEventListener('pointerup', event => {
 const gesture = gestures.get(event.pointerId)
 const tapped = gesture?.chord && !gesture.learned && findHit(...point(event))?.action === 'chord'
 finishGesture(event.pointerId)
 if (tapped) send(9)
})
for (const event of ['pointercancel', 'lostpointercapture'])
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
window.softFocusFilters = data => { browserFilters = data }
window.softFocusBank = data => {
 library = data
 refreshLibrary()
 paint()
}
window.softFocusSaved = ([id]) => {
 const index = sounds.findIndex(tone => tone.id === id && !tone.detached)
 openUserCollection(bankIndex(sounds[index]?.bank), index)
 paint()
}
window.softFocusSession = data => {
 session = data
 refreshLibrary()
 paint()
}
window.softFocusChord = ([state, notes = []]) => {
 chordAvailable = true
 chordState = state
 chordNotes = notes
 if (state === 3 && held) {
  releaseKeys()
  held = false
 }
 paint()
}
window.softFocusPresentation = ([narrow, open, mode = 0, standalone = false, page = -1]) => {
 standaloneAvailable = standalone
 if (mode !== monitorMode) monitorData = []
 monitorMode = mode
 if (compact !== narrow) {
  revealSelection = true
  if (narrow) picker = ''
 }
 compact = narrow
 if (page >= 0 && page !== tab) {
  act({action:'tab', id:page})
  if (homeMode) {
   homeMode.tab = page
   homeMode.expanded = false
   homeMode.menu = -1
  }
 }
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
