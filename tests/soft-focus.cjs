const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const vm = require('node:vm')

const root = path.resolve(__dirname, '..')
const prototype = 'docs/design/soft-focus/prototype'
const load = file => fs.readFileSync(path.join(root, file), 'utf8')
const messages = []
const handlers = new Map()
const timers = []
const surface = {
  innerHTML: '',
  addEventListener: (event, listener) => {
    const earlier = handlers.get(event)
    handlers.set(event, earlier ? e => { earlier(e); listener(e) } : listener)
  },
  getBoundingClientRect: () => ({left: 0, top: 0, width: 874, height: 402}),
  querySelector: () => null,
  setPointerCapture() {}
}
const run = vm.createContext({
  document: {getElementById: id => id === 'surface' ? surface : null},
  requestAnimationFrame: callback => callback(),
  window: {addEventListener() {}},
  setTimeout: callback => timers.push(callback), clearTimeout: id => { timers[id - 1] = null },
  IPlugSendMsg: message => messages.push(message.event ? Array.from(message.event) : JSON.parse(JSON.stringify(message)))
})
vm.runInContext([
  ...['base', 'state', 'full', 'act', 'library'].map(file => load(prototype + '/' + file + '.js')),
  load('ios/SoftFocus.js')
].join('\n'), run)
const evaluate = code => vm.runInContext(code, run)
const pointer = (event, x, y, pointerId = 1) =>
  handlers.get(event)({clientX: x, clientY: y, pointerId, preventDefault() {}})
const click = (x, y) => pointer('pointerdown', x, y)

assert.deepEqual(messages, [], 'Native initialization waits for the WebView navigation to finish')
const tabLabels = [[275, 'PLAY'], [328, 'OSC'], [387, 'FILTER'], [455, 'AMP/FX'], [520, 'ENV']]
for (const [index, [x, page]] of tabLabels.entries()) {
  click(x, 24)
  assert.match(surface.innerHTML, new RegExp('iPhone 16 Pro · ' + page))
  assert.deepEqual(messages.pop(), [8, index, 0], 'Landscape tab selection is sent to the native editor')
}
click(738, 25)
assert.equal(evaluate('editor'), true)
assert.doesNotMatch(surface.innerHTML, /keyboard-C3-C5/)
click(738, 25)
assert.equal(evaluate('editor'), false)
click(275, 25)
assert.deepEqual(messages.pop(), [8, 0, 0])

const fader = evaluate("hits.find(h => h.action === 'horizontal' && h.id === -1)")
assert(fader)
pointer('pointerdown', fader.x + 10, fader.y + 10)
pointer('pointermove', fader.x + fader.w - 5, fader.y + 10)
pointer('pointerup', fader.x + fader.w - 5, fader.y + 10)
assert.deepEqual(messages.map(message => message.slice(0, 2)), [[1, 36], [2, 36], [2, 36], [3, 36]])
messages.length = 0
evaluate('window.softFocusPatch([...p.slice(0, 16), 127, ...p.slice(17), 0, 0, 0, 0])')
assert.equal(evaluate('p[16]'), 127)
assert.equal(evaluate('offsets[0]'), 0)

pointer('pointerdown', 85, 340, 1)
pointer('pointerdown', 185, 340, 2)
pointer('pointerup', 85, 340, 1)
pointer('pointercancel', 185, 340, 2)
assert.deepEqual(messages, [[5, 48, 615], [5, 52, 615], [5, 48, 0], [5, 52, 0]])
messages.length = 0
click(680, 25)
pointer('pointerdown', 85, 340)
pointer('pointerup', 85, 340)
assert.deepEqual(messages, [[5, 48, 615]])
evaluate('window.softFocusRelease()')
assert.deepEqual(messages, [[5, 48, 615], [5, 48, 0]])

messages.length = 0
evaluate("window.softFocusFilters({collection:'Bank A', type:'Bass', query:'transit'}); browseAction('open')")
assert.equal(evaluate('sounds[selected].name'), 'Sub Transit')
evaluate("browseAction('preview')")
assert.equal(messages.at(-1).preset, 'audition')
assert.equal(messages.at(-1).id, 'factory.sub-transit')
const working = evaluate('p[16]')
evaluate("browseAction('cancel')")
assert.equal(evaluate('p[16]'), working)
assert.equal(messages.at(-1).preset, 'close')
evaluate("browseAction('open')")
assert.deepEqual(Array.from(evaluate('[groups[collection], types[kind], query]')), ['Factory', 'Bass', 'transit'])
evaluate("browseAction('showkeys')")
assert.equal(evaluate('groups[collection]'), 'Factory')
assert.equal(evaluate('keyAt(9, 110, ...compactKeyboard)'), 0)
assert.equal(evaluate('keyAt(53, 20, ...compactKeyboard)'), 1)
evaluate("browseAction('all')")
assert.deepEqual(messages.at(-1), {preset:'filters', collection:'All presets', type:'All types', query:''})
assert.equal(evaluate('browseKeys'), true)
evaluate("browseAction('cancel'); browseAction('open')")
assert.equal(evaluate('browseKeys'), false, 'Every preset browsing session begins with keys hidden')
evaluate("browseAction('preview', 1)")
assert.equal(evaluate('sounds[selected].name'), 'Sub Transit')
assert.equal(messages.at(-1).id, 'factory.sub-transit')
evaluate("browseAction('preview', 1)")
assert.equal(messages.at(-1).preset, 'stop')
evaluate("browseAction('preview', 0); browseAction('preview', 0)")
assert.equal(evaluate('sounds[selected].name'), 'Soft Focus')
evaluate("browseAction('star', selected)")
assert.equal(messages.at(-1).preset, 'favorite')
assert.doesNotMatch(evaluate('render()'), />Load<|>Done</)
evaluate("p[16] = (original[16] + 1) % 128; browseAction('pick', 1)")
assert.equal(evaluate('confirmLoad'), true)
assert.equal(messages.at(-1).preset, 'favorite', 'An edited patch waits for confirmation')
evaluate("browseAction('keep')")
assert.notEqual(evaluate('p[16]'), evaluate('original[16]'))
evaluate("browseAction('open'); browseAction('pick', 1); browseAction('discard')")
assert.equal(messages.at(-2).preset, 'select')
assert.equal(messages.at(-2).id, 'factory.sub-transit')
evaluate("browseAction('open'); browseAction('pick', loaded)")
assert.equal(evaluate('confirmLoad'), true, 'Reloading the edited preset also requires confirmation')
evaluate("browseAction('discard')")
assert.equal(messages.at(-2).id, 'factory.soft-focus')
evaluate("p = original.slice(); offsets = [0,0,0,0]; browseAction('open'); browseKeys = false; paint()")
click(285, 156)
assert.equal(messages.at(-2).preset, 'select', 'One landscape row tap loads the preset')
assert.equal(messages.at(-2).id, 'factory.sub-transit')
assert.equal(messages.at(-1).preset, 'close')

// Restore the artboards' demo patch and highlighted key for a geometry check.
const landscape = 'docs/design/soft-focus/landscape'
evaluate('p = original.slice(); offsets = [12, -8, 0, 6]; keysDown = new Set([6]); active = -1')
const pages = ['PLAY', 'OSC', 'FILTER', 'AMP-FX', 'ENV']
for (const [tab, page] of pages.entries()) {
  for (const [mode, editor, expanded] of [
    ['Editor', true, false], ['Split', false, false], ['Keys', false, true]
  ]) {
    const svg = evaluate(`tab = ${tab}; editor = ${editor}; expanded = ${expanded}; render()`)
    const reference = load(`${landscape}/${mode}-${page}.svg`)
    // The native stylesheet applies the reference tracking to the preset title.
    const withNativeTracking = svg.replace(/^<circle cx="213" cy="25"[^\n]*\n/m, '').replace(/letter-spacing="-0.7"([^>]*>Soft Focus<)/, 'letter-spacing="-0.95"$1')
    assert.equal(withNativeTracking, reference, `${mode}-${page} matches its source artboard`)
  }
}

for (const [pulse, saw, expected] of [[3, 1, true], [1, 3, true], [3, 3, true], [2, 2, false]]) {
  assert.equal(evaluate(`p[3] = ${pulse}; p[4] = ${saw}; enabled()`), expected)
}
evaluate('p = original.slice(); window.softFocusWaveforms({3: {3: [[.5, 1, .5, 0, true]]}})')
const pulseMenu = evaluate('tab = 1; editor = false; expanded = false; menu = 3; render()')
assert.match(pulseMenu, />PW\/PWM<\/text>/)
assert.match(pulseMenu, /stroke-dasharray="2 2"/)
evaluate('menu = -1')

// Soft Focus at T4=76: the two orientations use the same schematic units.
evaluate('tab = 4; editor = true; expanded = false; p[32] = 76')
assert.deepEqual(Array.from(evaluate('envelopeWidths()')), [24,41,52,52,76])
for (const wide of [true, false]) {
  const diagram = evaluate(`editor = ${wide}; render()`)
  for (const label of ['T1','T2','T3','Hold','T4']) assert(diagram.includes('>'+label+'</text>'))
  const guides = Array.from(diagram.matchAll(/<path d="M([\d.]+) [^"]+"[^>]*stroke-dasharray="3 3"/g),
                            match => Number(match[1]))
  assert.deepEqual(guides, [24,65,117,169].map(x => x / 245 * (wide ? 290 : 289)))
}
evaluate('p[26] = p[28] = p[30] = p[32] = 0')
assert.deepEqual(Array.from(evaluate('envelopeWidths()')), [20,20,20,52,20])
evaluate('p = original.slice(); editor = true')
evaluate(`window.softFocusBank({
 user:[{id:'user.fixture', bank:'personal', name:'Patch <Bright>', values:[...original, 0, 0, 0, 0]}],
 favorites:['user.fixture'], recent:[]
}); window.softFocusSession({id:'user.fixture',name:'Patch <Bright>',baseline:[...original,0,0,0,0]})`)
assert.match(evaluate('render()'), /Patch &lt;Bright&gt;/)
assert.deepEqual(messages.at(-1), {preset:'code', id:'user.fixture', code:'11'})
evaluate("window.softFocusSaved(['user.fixture'])")
assert.equal(evaluate('collectionBank().name'), 'My Presets')
assert.equal(evaluate('sounds[selected].id'), 'user.fixture')
evaluate("window.softFocusBank({user:[], favorites:[], recent:[]})")
assert.equal(evaluate('sounds[loaded].name'), 'Patch <Bright>')
assert.equal(evaluate('sounds[loaded].detached'), true)
assert.deepEqual(messages.at(-1), {preset:'code', id:'user.fixture', code:''})
evaluate('window.softFocusSession({id:factory[1].id,name:factory[1].name,baseline:[...factory[1].patch,...factory[1].mods]})')
assert.deepEqual(messages.at(-1), {preset:'code', id:'factory.sub-transit', code:'A02'})

// Codes restart in each bank and follow the Juno's bank and sound digits.
evaluate(`window.softFocusBank({
 user:Array.from({length:67}, (_, i) => ({id:'user.' + i, bank:i < 66 ? 'bank.many' : 'personal', name:'Tone ' + i, values:[...original, 0, 0, 0, 0]})),
 banks:[{id:'bank.many', name:'Many'}], favorites:[], recent:[]})`)
assert.deepEqual(Array.from(evaluate("[0, 7, 8, 63, 64, 66].map(i => sounds.find(tone => tone.id === 'user.' + i).code)")),
                 ['11', '18', '21', '88', '#65', '11'])
assert.equal(evaluate('results(factoryCollection).length'), 64)

// Exact duplicates are handled inside each bank, and imports reveal their bank.
evaluate(`
 const values = [...original, 0, 0, 0, 0]
 const row = {id:'user.original', bank:'existing', name:'Twin', values}
 const duplicate = {...row, id:'user.duplicate'}
 const otherBank = {...row, id:'user.import', bank:'bank.fixture'}
 const tweaked = {...row, id:'user.tweaked', values:[...values.slice(0,39), 1]}
 window.softFocusBank({user:[row, duplicate, otherBank, tweaked],
   banks:[{id:'bank.fixture', name:'Factory <A>'}], favorites:[], recent:[]})
 window.softFocusSaved(['user.import'])
`)
assert.equal(evaluate('collectionBank().name'), 'Factory <A>')
evaluate("window.softFocusFilters({collection:'bank.fixture', type:'User', query:'Twin'}); browseAction('open')")
assert.equal(evaluate('collectionBank().id'), 'bank.fixture')
assert.equal(evaluate('query'), 'Twin')
evaluate("browseAction('cancel')")
assert.deepEqual(Array.from(evaluate('results().map(i => sounds[i].id)')), ['user.import'])
assert.equal(evaluate('duplicatePresetGroups(library.user).length'), 1)
assert.deepEqual(Array.from(evaluate('duplicatePresetGroups(library.user)[0].map(row => row.id)')), ['user.original', 'user.duplicate'])
// MKS-50 patches that differ only in how they play are not duplicates.
evaluate(`
 const patch = {...library.user[0], id:'user.patch', name:'Patch', performance:true, chord:[60,64]}
 var played = [patch, {...patch, id:'user.chord', chord:[60,63]}, {...patch, id:'user.plain', performance:false},
  {...patch, id:'user.glide', values:Object.assign([...patch.values], {40:9})}]
`)
assert.equal(evaluate('duplicatePresetGroups(played).length'), 0)
assert.equal(evaluate("duplicatePresetGroups([...played, {...played[1], id:'user.copy'}]).length"), 1)
evaluate(`window.softFocusBank({...library, user:library.user.filter(row => row.bank !== 'bank.fixture'), banks:[]})`)
assert.equal(evaluate('collection'), evaluate('userCollection'))

// Native PLAY replaces the static preview only after presentation.
messages.length = 0
evaluate('tab = 0; editor = true; expanded = false; window.softFocusPresentation([false, false, 0])')
assert.deepEqual(messages.at(-1), [6, 0, 1])
assert.match(surface.innerHTML, />Filter</)
assert.doesNotMatch(surface.innerHTML, /FFT/)
evaluate('window.softFocusMonitor([0, [[3,.5,0,2],[3,.5,1,2]]])')
assert.equal(evaluate('monitorOverlay().match(/<circle/g).length'), 2)
assert.doesNotMatch(evaluate('monitorOverlay()'), /NaN/)
evaluate('p[31] = 127; paint(); window.softFocusMonitor([0, [[4,.5,0,1]]])')
assert.match(evaluate('monitorOverlay()'), /cy="236"/, 'Halfway through T4 follows the drawn release')
click(655, 80)
assert.deepEqual(messages.at(-1), [6, 1, 1])
assert.match(surface.innerHTML, /frequency-response/)
evaluate('window.softFocusMonitor([1, [0,1000,0]])')
assert.match(evaluate('monitorOverlay()'), /M514.0 337.0L658.5 135.0/)
click(640, 220)
assert.equal(evaluate('tab'), 0)
assert.equal(evaluate('graphExpanded'), false)
click(387, 24)
assert.equal(evaluate('tab'), 2)
assert.deepEqual(messages.at(-1), [6, 1, 2])
assert.match(surface.innerHTML, /M66.0 337.0L210.5 135.0/)
click(275, 25)
click(755, 80)
assert.deepEqual(messages.at(-1), [6, 2, 1])
evaluate('window.softFocusMonitor([2, [500,1000,500]])')
assert.match(evaluate('monitorOverlay()'), /M509.0 236.0L658.5 135.0/)
click(550, 80)
click(640, 220)
assert.equal(evaluate('tab'), 0)
click(520, 24)
assert.equal(evaluate('tab'), 4)
assert.deepEqual(messages.at(-1), [6, 0, 2])

// Expand the live graph, switch sources without leaving it, then return to PLAY.
click(275, 25)
click(788, 82)
assert.match(surface.innerHTML, /id="full-graph"/)
assert.doesNotMatch(surface.innerHTML, /tone-modify/)
assert.equal(evaluate('subscribed'), 0)
evaluate('window.softFocusMonitor([0, [[4,.5,0,1]]])')
assert.match(evaluate('monitorOverlay()'), /cy="208"/)
click(410, 32)
assert.equal(evaluate('subscribed'), 1)
evaluate('window.softFocusMonitor([1, [0,1000,0]])')
assert.match(evaluate('monitorOverlay()'), /M66.0 337.0L437.0 79.0L808.0 337.0/)
click(650, 32)
assert.equal(evaluate('subscribed'), 2)
evaluate('window.softFocusMonitor([2, [500,1000,500]])')
assert.match(evaluate('monitorOverlay()'), /M66.0 208.0L437.0 79.0/)
click(788, 32)
assert.match(surface.innerHTML, /tone-modify/)
assert.equal(evaluate('monitorMode'), 2)
assert.match(evaluate('monitorOverlay()'), /M509.0 236.0L658.5 135.0/)

for (const wide of [true, false]) {
 for (const [page, x] of [[2,149], [3,wide ? 520 : 562], [4,191]]) {
  evaluate(`editor = ${wide}; tab = ${page}; paint()`)
  if (page === 2) {
   assert.deepEqual(messages.at(-1), [6, 1, 2])
   assert.equal(evaluate('monitorMode'), 2, 'Filter page leaves PLAY on Scope')
   assert.match(surface.innerHTML, /id="monitor-overlay"/)
   evaluate('window.softFocusMonitor([1, [0,1000,0]])')
   assert.match(evaluate('monitorOverlay()'), wide ? /M66.0 337.0L210.5 135.0/ : /M66.0 188.0L210.5 95.0/)
  }
  if (page === 4) {
   assert.deepEqual(messages.at(-1), [6, 0, 2])
   assert.equal(evaluate('monitorMode'), 2, 'ENV leaves PLAY on Scope')
   assert.match(surface.innerHTML, /id="monitor-overlay"/)
   evaluate('window.softFocusMonitor([0, [[4,.5,0,1]]])')
   assert.match(evaluate('monitorOverlay()'), wide ? /cy="236"/ : /cy="141.5"/)
  }
  click(x, wide ? 83 : 74)
  if (page === 4) assert.match(surface.innerHTML, /cy="208"/)
  if (page === 2) assert.match(surface.innerHTML, /M66.0 337.0L437.0 79.0/)
  assert.match(surface.innerHTML, /id="full-graph"/)
  assert.doesNotMatch(surface.innerHTML, /keyboard-C3-C5|NaN/)
  messages.length = 0
  click(420, 200)
  assert.equal(evaluate('graphExpanded'), true)
  assert.equal(messages.length, 0, 'No hidden key or fader hits')
  click(788, 32)
  assert.equal(evaluate('graphExpanded'), false)
  assert.equal(evaluate('tab'), page)
  assert.equal(evaluate('editor'), wide)
  assert.equal(surface.innerHTML.includes('keyboard-C3-C5'), !wide)
  click(page === 3 ? 540 : 200, wide ? 225 : 120)
  assert.equal(evaluate('graphExpanded'), false)
  assert.equal(evaluate('tab'), page)
  assert.equal(evaluate('editor'), wide)
  assert.equal(messages.length, 0, 'Graph taps do not send notes or edit parameters')
 }
}

evaluate("browseAction('open'); browseKeys = false; browseAction('preview')")
assert.deepEqual(messages.at(-1), [6, 3, 2])
assert.match(surface.innerHTML, /id="monitor-overlay"/)
evaluate('window.softFocusMonitor([0, [[0,0,0,1]]])')
assert.equal(evaluate('monitorOverlay()'), '', 'Main voices cannot drive preset auditions')
evaluate('window.softFocusMonitor([3, [[0,0,0,1]]])')
assert.match(evaluate('monitorOverlay()'), /cx="556" cy="231"/)
evaluate("browseAction('preview')")
assert.deepEqual(messages.at(-1), [6, 0, 0])
assert.doesNotMatch(surface.innerHTML, /id="monitor-overlay"/)

// Exercise the real pointer handlers and balanced host gestures.
evaluate("browseAction('cancel'); editor = false; tab = 4; p = original.slice(); paint()")
function dragPoint(index, dx, dy, end = 'pointerup') {
 const {x, y} = evaluate(`graphHandles[${index}]`)
 messages.length = 0
 pointer('pointerdown', x, y)
 pointer('pointermove', x + dx, y + dy)
 pointer(end, x + dx, y + dy)
}
dragPoint(0, 16, -5)
assert(evaluate('p[26] > original[26] && p[27] > original[27]'))
assert.deepEqual(messages.map(m => m.slice(0, 2)), [[1,26],[1,27],[2,26],[2,27],[3,26],[3,27]])
assert.equal(evaluate('graphExpanded'), false)
click(191, 74)
dragPoint(3, -32, -80)
assert(evaluate('p[32] > original[32]'))
assert.deepEqual(messages.map(m => m.slice(0, 2)), [[1,32],[2,32],[3,32]])
click(788, 32)
evaluate('tab = 2; paint()')
dragPoint(0, 20, -5, 'pointercancel')
assert(evaluate('p[16] > original[16] && p[17] > original[17]'))
assert.deepEqual(messages.map(m => m.slice(0, 2)), [[1,16],[1,17],[2,16],[2,17],[3,16],[3,17]])
assert.equal(evaluate('gestures.size'), 0)
evaluate('tab = 0; editor = true; monitorMode = 1; paint()')
dragPoint(0, -1000, 1000)
assert.deepEqual(Array.from(evaluate('[p[16],p[17]]')), [0, 0])
assert.equal(evaluate('tab'), 0)

evaluate('menu = -1; window.softFocusPresentation([false, false, 1, true])')
assert.match(surface.innerHTML, /id="settings"/)
assert.doesNotMatch(surface.innerHTML, />MIDI</)
messages.length = 0
click(789, 25)
assert.deepEqual(messages, [[7, 0, 0]])
click(430, 25)
assert.equal(evaluate('tab'), 3)
assert(!evaluate("hits.some(h => h.action === 'chord')"), 'Chord waits for native state')

// The plug-in and the app share one Chord control in every layout.
for (const standalone of [true, false]) {
  evaluate(`window.softFocusPresentation([false, false, 1, ${standalone}]); octave = 1`)
  for (const [editing, wideKeys] of [[true, false], [false, false], [false, true]]) {
    evaluate(`editor = ${editing}; expanded = ${wideKeys}; window.softFocusChord([0, []])`)
    const chords = evaluate("hits.filter(h => h.action === 'chord')")
    assert.equal(chords.length, 1)
    const x = chords[0].x + 10, y = 15
    const settings = evaluate("hits.find(h => h.action === 'settings')")
    assert.equal(Boolean(settings), standalone)
    const others = evaluate("hits.filter(h => ['oct','hold','keyboard','expand','settings'].includes(h.action))")
    for (const other of others)
      assert(other.x >= chords[0].x + chords[0].w || other.x + other.w <= chords[0].x, `Chord does not overlap ${other.action}`)
    assert.match(surface.innerHTML, /aria-label="Chord Memory empty, tap to learn"/)

    messages.length = 0
    pointer('pointerdown', x, y)
    assert.deepEqual(messages, [], 'A press waits to become a tap or a hold')
    pointer('pointerup', x, y)
    assert.deepEqual(messages, [[9, 0, 0]])
    assert.equal(timers.at(-1), null, 'A tap cancels the hold')

    messages.length = 0
    pointer('pointerdown', x, y)
    timers.at(-1)()
    pointer('pointerup', x, y)
    assert.deepEqual(messages, [[9, 1, 0]], 'A hold learns once and its release is not a tap')

    messages.length = 0
    pointer('pointerdown', x, y)
    pointer('pointercancel', x, y)
    pointer('pointerdown', x, y)
    pointer('pointerup', x, 300)
    assert.deepEqual(messages, [], 'Cancelled and slid-off presses do nothing')

    evaluate("window.softFocusChord([3, ['E4','G4','C5']])")
    assert.match(surface.innerHTML, />Learn</)
    assert.match(surface.innerHTML, /aria-label="Chord Memory learning, tap to cancel, E4 G4 C5"/)
    assert(!evaluate("hits.some(h => h.action === 'hold')"))
    const pending = timers.length
    pointer('pointerdown', x, y)
    assert.equal(timers.length, pending, 'Holding while learning cannot restart it')
    pointer('pointerup', x, y)
    assert.deepEqual(messages, [[9, 0, 0]])

    evaluate("window.softFocusChord([2, ['E4','G4','C5']])")
    assert.match(surface.innerHTML, />E G C</)
    assert.match(surface.innerHTML, /aria-label="Chord Memory on, E4 G4 C5"/)
    assert.equal(evaluate("hits.some(h => h.action === 'hold')"), !editing)
    evaluate("window.softFocusChord([1, ['C#4','D#4','F#4','G#4','A#4','C#5']])")
    assert.match(surface.innerHTML, />C# D# [+]4</)
    assert.match(surface.innerHTML, /aria-label="Chord Memory off, /)
  }
}
evaluate("editor = false; expanded = false; window.softFocusChord([3, []])")
messages.length = 0
pointer('pointerdown', 85, 340)
pointer('pointerup', 85, 340)
assert.deepEqual(messages, [[5, 60, 743], [5, 60, 0]], 'The native bridge receives the played pitch and its keyboard octave')
evaluate("held = true; sounding.add(0); window.softFocusChord([2, []]); window.softFocusChord([3, []])")
assert.equal(evaluate('held || sounding.size > 0'), false, 'Learning releases held keys')
evaluate('window.softFocusChord([2, []])')
evaluate('window.softFocusPresentation([false, false, 1, false])')
assert.doesNotMatch(surface.innerHTML, /id="settings"/)

evaluate("window.softFocusPresentation([false, false, 1, true]); browseAction('open')")
messages.length = 0
evaluate("browseAction('import-sysex')")
assert.equal(messages.at(-1).preset, 'import-sysex')
evaluate("browseAction('export-sysex')")
assert.equal(messages.at(-1).preset, 'export-sysex')
assert.equal(messages.at(-1).values.length, 48)
evaluate("browseAction('cancel')")

evaluate('window.softFocusPresentation([false, false, 0, false, 4])')
assert.match(surface.innerHTML, /iPhone 16 Pro · ENV/)
evaluate('window.softFocusPresentation([false, false, 0, false])')
assert.match(surface.innerHTML, /iPhone 16 Pro · ENV/, 'A resize in the same orientation keeps the current tab')
evaluate("browseAction('open'); window.softFocusPresentation([true, false, 0, false]); window.softFocusPresentation([false, false, 0, false, 2]); browseAction('cancel')")
assert.match(surface.innerHTML, /iPhone 16 Pro · FILTER/, 'Closing the browser keeps the shared tab after rotation')

evaluate(`window.softFocusEnvelopeTimes([
  {26:['T1', Array(128).fill(.412)], 32:['T4', Array(128).fill(2.27)]},
  {0:1, 16:2}
]); editor = false; tab = 4; p = original.slice(); offsets[1] = 0; paint()`)
const timeFader = evaluate("hits.find(h => h.action === 'slide' && h.id === 26)")
pointer('pointerdown', timeFader.x + 2, timeFader.y + 2)
assert.match(surface.innerHTML, new RegExp('T1  ' + evaluate('p[26]') + ' · 412 ms'))
pointer('pointercancel', timeFader.x + 2, timeFader.y + 2)
assert.doesNotMatch(surface.innerHTML, /envelope-time-readout/)

evaluate('offsets[1] = 16')
click(191, 74)
const releaseHandle = evaluate('graphHandles[3]')
pointer('pointerdown', releaseHandle.x, releaseHandle.y)
pointer('pointermove', releaseHandle.x - 10, releaseHandle.y)
assert.match(surface.innerHTML, new RegExp('T4  ' + evaluate('p[32]') + ' · 4[.]54 s'))
pointer('pointerup', releaseHandle.x - 10, releaseHandle.y)
assert.doesNotMatch(surface.innerHTML, /envelope-time-readout/)

for (const wide of [false, true]) {
  evaluate(`tab = 0; graphExpanded = false; editor = ${wide}; offsets[4] = 0; offsets[6] = 32; paint()`)
  const glide = evaluate("hits.find(h => h.action === 'horizontal' && h.id === -5)")
  assert(glide)
  const y = glide.y + glide.h / 2
  messages.length = 0
  pointer('pointerdown', glide.left + glide.span / 2, y)
  pointer('pointerup', glide.left + glide.span / 2, y)
  assert.deepEqual(messages, [[1,40,0], [2,40,64], [3,40,0]])
  const toggle = evaluate("hits.find(h => h.action === 'portamento')")
  click(toggle.x + 4, toggle.y + 8)
  assert.deepEqual(messages.at(-1), [4,41,1])
  const sensitivity = evaluate("hits.find(h => h.action === 'horizontal' && h.id === -7)")
  pointer('pointerdown', sensitivity.left + sensitivity.span, y)
  pointer('pointerup', sensitivity.left + sensitivity.span, y)
  assert.deepEqual(messages.slice(-3), [[1,42,0], [2,42,127], [3,42,0]])
  evaluate("operate({action:'reset',id:0})")
  assert.deepEqual(Array.from(evaluate('offsets.slice(4)')), [64,1,127,100,0,127,0,0])
  evaluate('offsets[5] = 0')
}

// Compare appears with the first edit and plays the saved sound only while held.
for (const [editing, wideKeys] of [[true, false], [false, false], [false, true]]) {
  evaluate(`editor = ${editing}; expanded = ${wideKeys}; tab = 1; p = original.slice(); offsets.splice(0, 4, 0, 0, 0, 0)
    window.softFocusSession({id:factory[0].id, name:factory[0].name, baseline:[...original, ...factory[0].mods]})`)
  const find = () => evaluate("hits.find(h => h.action === 'compare')")
  assert(!find(), 'Compare hides without edits')
  evaluate('offsets[4] = 50; offsets[7] = 120; offsets[8] = -3; paint()')
  assert(!find(), 'Player settings are not edits to the sound')
  evaluate('offsets[10] = 5; paint()')
  assert(find(), 'Key shift is part of the sound')
  evaluate('offsets[10] = 0; p[16] = 12; paint()')
  const compare = find()
  assert(!evaluate('hits').some(h => h.action !== 'compare' && h.x + h.w > compare.x && h.y + h.h > compare.y && h.y < compare.y + compare.h))
  messages.length = 0
  pointer('pointerdown', compare.x + 20, compare.y + 20)
  assert.deepEqual(messages, [[10, 0, 1]])
  assert.match(surface.innerHTML, />Saved</)
  assert.equal(evaluate('p[16]'), 12, 'The editor keeps the edits')
  pointer('pointerup', compare.x + 20, compare.y + 20)
  assert.deepEqual(messages, [[10, 0, 1], [10, 0, 0]])
  assert.match(surface.innerHTML, />Compare</)
  pointer('pointerdown', compare.x + 20, compare.y + 20)
  evaluate('window.softFocusRelease()')
  assert.deepEqual(messages.at(-1), [10, 0, 0])
}

console.log('Soft Focus native bridge passed navigation, parameter edits, patch updates, multitouch and Hold.')
console.log('All 15 Soft Focus landscape editor artboards matched the reference SVG markup.')
