const fs = require('node:fs')
const vm = require('node:vm')
const [state, library, output] = process.argv.slice(2)
const sounds = vm.runInNewContext(
  fs.readFileSync(state, 'utf8') + '\n' + fs.readFileSync(library, 'utf8') + '\n sounds'
)
const quote = JSON.stringify
const rows = sounds.map(({code, name, patch}) => {
  const id = 'factory.' + name.toLowerCase().replaceAll(' ', '-')
  // The native browser initializes all factory performance offsets to zero.
  return `  {${quote(id)}, ${quote(name)}, '${code[0]}', {${[...patch, 0, 0, 0, 0].join(', ')}}},`
})
const header = [
  '#pragma once', '#include "Patch.h"', 'namespace juno {',
  'struct FactoryProgram {',
  '  const char* id;', '  const char* name;', '  char bank;',
  '  std::array<int, legacyParameterCount> values;', '};',
  'inline constexpr FactoryProgram factoryPrograms[]{', ...rows, '};', '}', ''
].join('\n')
fs.writeFileSync(output, header)
