import test from 'node:test'
import assert from 'node:assert/strict'
import {createDemo} from '../public/demo.js'

function fixture() {
  let time = 0
  const game = createDemo(() => time)
  const state = (seat = 1) => game.snapshot(seat)
  const send = (type, id, fields = {}, seat = 1) =>
    game.act(seat, {type, id, revision: state(seat).revision, ...fields}).ok
  const item = (id, seat) => state(seat).items.find(i => i.id === id)
  return {game, state, send, item, advance: ms => { time += ms }}
}

test('phone settings are private, healing and costs are shared and cannot replay', () => {
  const {state, send, item} = fixture()
  const old = state(4)
  assert.ok(send('favorite', 'bread'))
  assert.ok(item('bread').favorite && !item('bread', 2).favorite)
  assert.ok(send('pin', 'catch'))
  assert.equal(state(4).revision, old.revision)
  assert.ok(send('use', 'potion', {target: 4}))
  assert.equal(state(2).players[3].hp, old.players[3].hp + 2)
  assert.equal(item('potion', 3).count, 2)
  assert.ok(!send('use', 'potion', {target: 4, revision: old.revision}, 4))
  assert.ok(!send('use', 'potion', {target: 3}))
  assert.equal(item('potion').count, 2)
})

test('competing orders pay once, batch credits once, elapsed effects expire', () => {
  const {state, send, item, advance, game} = fixture()
  const revision = state(2).revision
  assert.ok(send('craft', 'iron', {quantity: 16}))
  assert.ok(!send('craft', 'iron', {revision}, 2))
  assert.ok(!send('craft', 'gold'))
  assert.equal(item('ironOre').count, 0)
  advance(96000)
  assert.equal(item('iron').count, 30)
  assert.equal(state().players[1].effects.length, 0)
  assert.equal(state().jobs.length, 0)
  assert.ok(!send('craft', 'iron'))
  assert.equal(item('iron').count, 30)
  game.setNearby(1, 'Furnace', false)
  assert.ok(!send('craft', 'gold'))
})

test('placements, interruptions and controller fallback never debit construction', () => {
  const {game, state, item, send} = fixture()
  const wood = item('wood').count
  assert.ok(send('build', 'bridge'))
  assert.equal(state().blocked, 'placement')
  assert.ok(!send('buy', 'wood'))
  assert.ok(send('cancelPlacement'))
  assert.ok(send('build', 'bridge'))
  game.interrupt('story')
  assert.equal(state(3).blocked, 'story')
  assert.ok(!send('learn', 'mining'))
  game.interrupt(null)
  assert.equal(state().blocked, null)
  game.release(1)
  assert.equal(state().mode, 'tv')
  assert.ok(!send('deposit', 'wood'))
  assert.ok(send('mode', null, {mode: 'phone'}))
  assert.equal(item('wood').count, wood)
})

test('vault, markets, skill points and islands guard shared quantities', () => {
  const {state, send, item} = fixture()
  const {coins, points} = state()
  assert.ok(send('deposit', 'wood', {quantity: 10}))
  assert.equal(item('wood', 3).vault, 35)
  assert.ok(send('withdraw', 'wood', {quantity: 10}, 3))
  assert.equal(item('wood').count, 142)
  assert.ok(send('buy', 'ruby'))
  assert.ok(!send('buy', 'ruby'))
  assert.ok(send('sell', 'ruby'))
  assert.equal(state().coins, coins - 120 + 50)
  assert.ok(send('learn', 'mining'))
  assert.ok(!send('learn', 'mining'))
  assert.equal(state().points, points - 1)
  assert.ok(send('land', 'north'))
  assert.ok(!send('land', 'north'))
  assert.ok(!send('land', 'west'))
})

test('invalid inputs and edits to snapshots never mutate internal values', () => {
  const {game, state, send} = fixture()
  const before = state()
  const copy = state()
  copy.players[0].energy = 0
  copy.recipes[0].needs.coal = 100
  for (const quantity of [-1, 0, 0.1, '1', Infinity, 1e17, null]) assert.ok(!send('sell', 'ruby', {quantity}))
  assert.ok(!send('buy', '__proto__'))
  assert.ok(!send('use', 'berry', {target: 5}))
  assert.ok(!game.act(1, null).ok)
  assert.deepEqual(state(), before)
})
