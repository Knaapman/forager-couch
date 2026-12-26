// Standalone phone preview and shared LAN demo use the same in-memory world.
// Names, costs, durations and restores below are examples, never game data.
const catalogue = [
  // id, label, category, pack, vault, value, description, [health, stamina]
  ['wood', 'Wood', 'Materials', 142, 25, 1, 'A sturdy building material. Use it for bridges, workshops or charcoal.'],
  ['stone', 'Stone', 'Materials', 86, 40, 1, 'Quarried from rocks. Smelt it into bricks or build a furnace.'],
  ['ironOre', 'Iron ore', 'Materials', 32, 0, 1, 'Smelt with coal at a furnace to make iron ingots.'],
  ['goldOre', 'Gold ore', 'Materials', 18, 12, 2, 'Refine this glittering ore into gold ingots.'],
  ['coal', 'Coal', 'Materials', 24, 0, 1, 'Fuel for the furnace. Burn wood to replenish your supply.'],
  ['berry', 'Berries', 'Food', 28, 4, 1, 'A handful of wild berries makes a quick snack while exploring.', [0, 12]],
  ['orange', 'Orange', 'Food', 9, 0, 2, 'A juicy snack from the grasslands.', [0, 18]],
  ['beet', 'Beet', 'Food', 6, 0, 2, 'A crunchy root vegetable that restores stamina.', [0, 15]],
  ['iron', 'Iron ingot', 'Materials', 14, 8, 3, 'Refined iron for forging tools, keys and steel.'],
  ['gold', 'Gold ingot', 'Materials', 7, 3, 5, 'Precious metal for keys, banks and advanced machinery.'],
  ['brick', 'Brick', 'Materials', 12, 10, 3, 'Kiln-fired stone for permanent structures.'],
  ['steel', 'Steel', 'Materials', 3, 0, 12, 'A strong alloy for upgrading workshops and equipment.'],
  ['glass', 'Glass', 'Materials', 4, 0, 4, 'Sand heated until clear. Use it to make bottles.'],
  ['sand', 'Sand', 'Materials', 17, 0, 1, 'Dig near the coast to find more sand for glass.'],
  ['fiber', 'Fiber', 'Materials', 38, 6, 1, 'Spin this soft plant fiber into thread at the sewing station.'],
  ['thread', 'Thread', 'Materials', 13, 0, 2, 'Spun fiber used to stitch leather and sew equipment.'],
  ['leather', 'Leather', 'Materials', 5, 0, 6, 'Stitched hide for boots, bags and other gear.'],
  ['flower', 'Flower', 'Materials', 23, 0, 1, 'A colorful bloom used in alchemy and island requests.'],
  ['wheat', 'Wheat', 'Materials', 8, 0, 1, 'Harvest this golden grain from a field.'],
  ['fish', 'Fish', 'Food', 11, 0, 2, 'A fresh catch from a fish trap.', [0, 20]],
  ['bread', 'Bread', 'Food', 4, 2, 4, 'A filling loaf for longer trips.', [0, 30]],
  ['meat', 'Cooked meat', 'Food', 3, 0, 5, 'A hearty meal that restores a heart and stamina.', [1, 25]],
  ['egg', 'Egg', 'Food', 7, 0, 2, 'A quick snack collected from chickens.', [0, 10]],
  ['potion', 'Healing potion', 'Supplies', 3, 1, 20, 'Restores missing hearts to you or a standing teammate.', [2, 0]],
  ['ruby', 'Ruby', 'Valuables', 2, 1, 50, 'A deep red gem prized by merchants.'],
  ['emerald', 'Emerald', 'Valuables', 1, 0, 50, 'A rare green gem found in stone.'],
  ['crystal', 'Crystal', 'Valuables', 5, 0, 10, 'A luminous shard from the winter biome.'],
  ['bone', 'Bone', 'Materials', 12, 0, 2, 'A skeleton drop used in alchemy and equipment.'],
  ['jelly', 'Jelly', 'Materials', 17, 0, 1, 'Slimes leave this sticky material behind.'],
  ['hide', 'Hide', 'Materials', 9, 0, 2, 'Combine with thread to make leather.'],
  ['bottle', 'Bottle', 'Supplies', 2, 0, 5, 'Carry an empty bottle to catch insects or fairies in the world.'],
  ['key', 'Key', 'Supplies', 1, 0, 10, 'Opens a locked chest on the island.']
].map(([id, name, category, count, vault, value, description, effect]) => ({
  id, name, category, count, vault, value, description,
  ...(effect && {restore: {hp: effect[0], energy: effect[1]}})
}))

const recipes = [
  ['iron', 'Furnace', {ironOre: 2, coal: 1}, 6],
  ['gold', 'Furnace', {goldOre: 2, coal: 1}, 8],
  ['brick', 'Furnace', {stone: 2, coal: 1}, 4],
  ['steel', 'Furnace', {iron: 2, gold: 2, coal: 1}, 12],
  ['glass', 'Furnace', {sand: 2, coal: 1}, 5],
  ['coal', 'Furnace', {wood: 2}, 3],
  ['key', 'Forge', {iron: 4, gold: 2}, 8],
  ['bottle', 'Forge', {glass: 2, thread: 1}, 7],
  ['thread', 'Sewing station', {fiber: 2}, 5],
  ['leather', 'Sewing station', {hide: 2, thread: 2}, 9],
  ['potion', 'Cauldron', {flower: 5, jelly: 3, bottle: 3}, 15]
].map(([id, station, needs, seconds]) => ({
  id, name: catalogue.find(item => item.id === id).name, icon: id, station, needs, seconds, output: 1
}))

const buildings = [
  ['furnace', 'Furnace', 'Smelt ores, glass and bricks.', {stone: 10}],
  ['forge', 'Forge', 'Forge keys, bottles and equipment.', {iron: 8, brick: 6}],
  ['table', 'Sewing station', 'Turn fiber and hide into thread and leather.', {wood: 12, fiber: 8}],
  ['mill', 'Windmill', 'Process your harvest into flour and seeds.', {wood: 30, brick: 10, thread: 8}],
  ['bridge', 'Bridge', 'Cross a tile of water between islands.', {wood: 4}],
  ['torch', 'Torch', 'Light up the island after sunset.', {wood: 2, coal: 1}],
  ['vault', 'Vault', 'Store stacks of materials outside the backpack.', {brick: 10, steel: 4}],
  ['market', 'Market', 'Trade goods for shared coins.', {wood: 20, brick: 8, leather: 5}],
  ['bank', 'Bank', 'Earn a steady supply of coins.', {gold: 12, steel: 5, brick: 20}]
].map(([id, name, description, needs]) => ({id, icon: id, name, description, needs}))

const skills = [
  ['industry', 'Industry', 'anvil', 'Gain experience when crafting at stations.', true],
  ['foraging', 'Foraging', 'berry', 'Grow more food in the wild.', true],
  ['economy', 'Economy', 'coin', 'Discover new ways to earn coins.', true],
  ['magic', 'Magic', 'crystal', 'Discover the secrets of enchanted materials.', true],
  ['mining', 'Mining', 'pickaxe', 'Find more minerals inside rocks.', false, 'foraging'],
  ['smelting', 'Smelting', 'furnace', 'Speed up work at furnaces.', false, 'industry'],
  ['trade', 'Trade', 'market', 'Find more offers in markets.', false, 'economy'],
  ['alchemy', 'Alchemy', 'potion', 'Discover new brews at the cauldron.', false, 'magic']
].map(([id, name, icon, description, learned, requires]) => ({id, name, icon, description, learned, requires}))

const gear = [
  ['Iron pickaxe', 'pickaxe', 'Break rocks and harvest trees.'],
  ['Slime sword', 'sword', 'A sticky blade for close combat.'],
  ['Shovel', 'shovel', 'Dig for buried treasure and sand.'],
  ['Short bow', 'bow', 'Strike distant targets with arrows.'],
  ['Big backpack', 'backpack', 'Adds room for shared inventory stacks.'],
  ['Leather boots', 'boots', 'Move faster between islands.'],
  ['Gloves', 'glove', 'Swing tools more quickly.'],
  ['Golden amulet', 'amulet', 'Collect extra materials when gathering.']
].map(([name, icon, description]) => ({name, icon, description}))

const requests = [
  {id: 'bouquet', name: 'Druid’s bouquet', icon: 'flower', needs: {flower: 30}},
  {id: 'catch', name: 'A fresh catch', icon: 'fish', needs: {fish: 10}},
  {id: 'gem', name: 'A collector’s wish', icon: 'ruby', needs: {ruby: 3, emerald: 2}}
]

const playerStats = [
  [4, 82, 'Protection', 'shield', 157],
  [3, 68, 'Energized', 'bolt', 94],
  [5, 93],
  [2, 47, 'Strength', 'sword', 203]
]

const isSeat = seat => Number.isInteger(seat) && seat >= 1 && seat <= 4
const ok = message => ({ok: true, message})
const fail = message => ({ok: false, message})
const byId = (rows, id) => rows.find(row => row.id === id)

/** Pass a millisecond clock to exercise progress and expiry without sleeping. */
export function createDemo(now = Date.now) {
  const started = now()
  const items = structuredClone(catalogue)
  const tree = structuredClone(skills)
  const islands = [
    {id: 'home', name: 'Home island', icon: 'island', owned: true, price: 0},
    {id: 'north', name: 'North', icon: 'island', owned: false, price: 750},
    {id: 'east', name: 'East', icon: 'island', owned: false, price: 1250},
    {id: 'south', name: 'South', icon: 'island', owned: false, price: 2400},
    {id: 'west', name: 'West', icon: 'island', owned: false, price: 15000}
  ]
  const offers = [
    ['wood', 3, 80], ['iron', 8, 24], ['coal', 3, 32], ['glass', 10, 12],
    ['potion', 55, 4], ['ruby', 120, 1], ['bread', 10, 6], ['steel', 30, 8]
  ].map(([id, buy, stock]) => ({id, buy, sell: byId(items, id).value, stock}))
  let coins = 12450, points = 2, interruption = null, crafted = 19
  const players = playerStats.map(([hp, energy, name, icon, seconds], i) => ({
    seat: i + 1, hp, maxHp: 5, energy, maxEnergy: 100,
    effects: name ? [{name, icon, seconds}] : []
  }))
  const seats = players.map(({seat}) => ({
    revision: 1, mode: 'phone', placement: null, outOfRange: new Set(),
    favorites: new Set(seat === 1 ? ['berry', 'potion'] : []),
    pins: new Set(seat === 1 ? ['key'] : [])
  }))
  const jobs = [{recipe: byId(recipes, 'thread'), seat: 3, quantity: 6, start: started}]
  const changed = () => seats.forEach(s => s.revision++)
  function tick() {
    const time = now()
    for (let i = jobs.length - 1; i >= 0; i--) {
      const {recipe, quantity, start} = jobs[i]
      if (time < start + recipe.seconds * quantity * 1000) continue
      byId(items, recipe.id).count += recipe.output * quantity
      crafted += quantity
      jobs.splice(i, 1)
      changed()
    }
    return time
  }

  function snapshot(seat) {
    if (!isSeat(seat)) throw new RangeError('Choose player 1 to 4.')
    const time = tick()
    const elapsed = Math.floor((time - started) / 1000)
    const s = seats[seat - 1]
    return structuredClone({
      seat, revision: s.revision, mode: s.mode,
      blocked: interruption ?? (s.placement ? 'placement' : null),
      players: players.map(p => ({
        ...p, effects: p.effects.map(e => ({...e, seconds: e.seconds - elapsed})).filter(e => e.seconds > 0)
      })),
      coins, level: 23, xp: 710, nextXp: 1000, points,
      items: items.map(item => ({...item, favorite: s.favorites.has(item.id)})),
      recipes: recipes.map(r => ({...r, pinned: s.pins.has(r.id)})),
      jobs: jobs.map(({recipe, seat: owner, quantity, start}) => ({
        name: recipe.name, station: recipe.station, icon: recipe.icon, seat: owner, quantity,
        seconds: recipe.seconds * quantity - Math.floor((time - start) / 1000),
        total: recipe.seconds * quantity
      })),
      buildings, skills: tree, lands: islands, market: offers, gear,
      feats: [
        {name: 'Gatherer', icon: 'wood', description: 'Collect 100 wood.', current: 100, target: 100},
        {name: 'Artisan', icon: 'forge', description: 'Craft 50 items.', current: Math.min(50, crafted), target: 50},
        {name: 'Explorer', icon: 'island', description: 'Own five islands.', current: islands.filter(i => i.owned).length, target: 5}
      ],
      requests: requests.map(r => ({...r, pinned: s.pins.has(r.id)}))
    })
  }

  function changeMode(s, mode) {
    if (!['phone', 'tv', 'dashboard'].includes(mode)) return fail('Unknown menu destination.')
    if (s.mode !== mode) {
      s.placement = null
      s.mode = mode
      s.revision++
    }
    return ok(mode === 'phone' ? 'Menus on this phone.' : 'Menus on TV.')
  }
  function release(seat) {
    if (!isSeat(seat)) return fail('Choose player 1 to 4.')
    return changeMode(seats[seat - 1], 'tv')
  }
  function interrupt(reason) {
    if (![null, 'story', 'boss'].includes(reason)) return fail('Unknown interruption.')
    interruption = reason
    for (const s of seats) s.placement = null
    changed()
    return ok(reason ? 'Continue on TV.' : 'Menus available.')
  }
  function setNearby(seat, station, nearby) {
    if (!isSeat(seat)) return fail('Choose player 1 to 4.')
    const s = seats[seat - 1]
    if (nearby) s.outOfRange.delete(station)
    else s.outOfRange.add(station)
    s.revision++
    return ok('Station range updated.')
  }

  function act(seat, action) {
    const time = tick()
    if (!isSeat(seat)) return fail('Choose player 1 to 4.')
    const s = seats[seat - 1]
    if (action?.revision !== s.revision) return fail('Things changed. Check the latest details and try again.')
    const {type, id, quantity = 1, target = seat} = action
    if (type === 'mode') return changeMode(s, action.mode)
    if (interruption || s.mode !== 'phone') return fail('Continue on TV.')
    if (s.placement && type !== 'cancelPlacement') return fail('Finish placing on TV first.')
    if (!Number.isSafeInteger(quantity) || quantity < 1 || quantity > 9999) return fail('Choose a valid quantity.')
    const item = byId(items, id)
    const recipe = byId(recipes, id)
    const local = message => { s.revision++; return ok(message) }
    const shared = message => { changed(); return ok(message) }
    const enough = (needs, n) => Object.entries(needs).every(([key, cost]) => byId(items, key).count >= cost * n)
    switch (type) {
      case 'favorite':
        if (!item?.restore) return fail('Only quick food and healing potions can be favorites.')
        if (s.favorites.delete(id)) return local('Favorite removed.')
        if (s.favorites.size >= 5) return fail('Remove one of your five favorites first.')
        s.favorites.add(id)
        return local('Added to favorites.')
      case 'pin':
        if (!recipe && !byId(requests, id)) return fail('Unknown goal.')
        if (s.pins.delete(id)) return local('Goal unpinned.')
        s.pins.add(id)
        return local('Goal pinned.')
      case 'use': {
        if (quantity !== 1 || !item?.restore || item.count < 1) return fail('No serving available.')
        if (!isSeat(target)) return fail('Select a teammate.')
        const player = players[target - 1]
        if (player.hp <= 0) return fail('Rescue this teammate on TV.')
        const hp = Math.min(player.maxHp - player.hp, item.restore.hp)
        const energy = Math.min(player.maxEnergy - player.energy, item.restore.energy)
        if (!hp && !energy) return fail('This player does not need that item.')
        player.hp += hp
        player.energy += energy
        item.count--
        return shared('P' + target + ' received ' + [hp && '+' + hp + ' health', energy && '+' + energy + ' stamina'].filter(Boolean).join(' and ') + '.')
      }
      case 'craft':
        if (!recipe) return fail('Unknown recipe.')
        if (s.outOfRange.has(recipe.station)) return fail('Move closer to the station.')
        if (jobs.some(job => job.recipe.station === recipe.station)) return fail('That station is busy.')
        if (!enough(recipe.needs, quantity)) return fail('Gather the missing materials first.')
        for (const [key, cost] of Object.entries(recipe.needs)) byId(items, key).count -= cost * quantity
        jobs.push({recipe, seat, quantity, start: time})
        return shared('Crafting ' + recipe.name + ' × ' + quantity + '.')
      case 'build': {
        const building = byId(buildings, id)
        if (!building || !enough(building.needs, 1)) return fail('Gather the missing materials first.')
        // Only a controller confirming placement in the world may spend materials.
        s.placement = id
        return local('Place ' + building.name + ' on TV.')
      }
      case 'cancelPlacement':
        if (!s.placement) return fail('No placement in progress.')
        s.placement = null
        return local('Placement canceled.')
      case 'learn': {
        const skill = byId(tree, id)
        if (!skill || skill.learned || !points) return fail('Skill unavailable.')
        if (skill.requires && !byId(tree, skill.requires)?.learned) return fail('Learn the previous skill first.')
        skill.learned = true
        points--
        return shared('Learned ' + skill.name + '.')
      }
      case 'land': {
        const island = byId(islands, id)
        if (!island || island.owned) return fail('Island unavailable.')
        if (coins < island.price) return fail('Not enough shared coins.')
        island.owned = true
        coins -= island.price
        return shared('Island purchased.')
      }
      case 'buy':
      case 'sell': {
        if (s.outOfRange.has('Market')) return fail('Move closer to the market.')
        const offer = byId(offers, id)
        if (!offer || !item) return fail('Offer unavailable.')
        if (type === 'buy') {
          if (offer.stock < quantity) return fail('Not enough stock.')
          if (coins < offer.buy * quantity) return fail('Not enough shared coins.')
          coins -= offer.buy * quantity
          offer.stock -= quantity
          item.count += quantity
          return shared('Bought ' + item.name + ' × ' + quantity + '.')
        }
        if (item.count < quantity) return fail('Not enough in your backpack.')
        item.count -= quantity
        coins += offer.sell * quantity
        return shared('Sold ' + item.name + ' × ' + quantity + '.')
      }
      case 'deposit':
      case 'withdraw': {
        if (s.outOfRange.has('Vault')) return fail('Move closer to the vault.')
        if (!item) return fail('Unknown item.')
        const delta = type === 'deposit' ? quantity : -quantity
        if (delta > item.count || -delta > item.vault) return fail('Not enough in that stack.')
        item.count -= delta
        item.vault += delta
        return shared(type === 'deposit' ? 'Stored in the vault.' : 'Moved to the backpack.')
      }
      default:
        return fail('Unknown action.')
    }
  }
  return {snapshot, act, release, interrupt, setNearby}
}
