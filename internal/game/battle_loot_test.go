package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleRewardItemOwnership(t *testing.T) {
	for _, full := range []bool{false, true} {
		q, l := skillAttackFixture(t, 1, "")
		w, err := NewWorld(q.data, Capacity{Connections: 1, Pets: 1, NPCs: 1, Objects: 2, Items: 21, Battles: 1})
		if err != nil {
			t.Fatal(err)
		}
		actor, _ := w.players.Acquire(Actor{})
		p := &Presence{Actor: actor}
		w.byKey[character.Key{}] = p
		l.State.ItemLimit = 48
		l.Items = make([]*character.Item, 48)
		if full {
			for i := 8; i < 28; i++ {
				l.Items[i] = &character.Item{}
			}
		}
		spawn := &BattleSpawn{BattleEnemy: &character.BattleEnemy{Experience: 100}}
		q.Entry(2).Actor.Spawn = spawn
		for i := 8; i <= 23; i++ {
			item := &character.Item{Fields: [79]int32{1: int32(i), 63: 1}, Text: [13]string{1: "掉落"}}
			var ok bool
			spawn.Items[i], ok = w.items.Acquire(OwnedItem{Item: item, Slot: i})
			if !ok {
				t.Fatal(i)
			}
		}
		stolen := spawn.Items[23]
		q.Round = 1
		if !q.accountDeath(&q.Entry(2).Actor, []int{0}, false, false) || q.loot == nil || len(q.loot.pool) != 15 || w.FreeItemSlots() != 5 {
			t.Fatal("death", w.FreeItemSlots())
		}
		if _, live := w.items.Lookup(stolen); live {
			t.Fatal("steal-only item retained")
		}
		w.releaseSpawn(spawn)
		if !q.prepareRewards(nil) || !q.distributeLoot() {
			t.Fatal("distribution")
		}
		if !full {
			if w.grantItems(q.BattleRuntime, 0, nil) {
				t.Fatal("stale recipient")
			}
			if q.Roster[0][0].Fields[73] < 0 {
				t.Fatal("lost reward")
			}
		}
		for range 2 {
			if !q.distributeLoot() || !w.grantItems(q.BattleRuntime, 0, p) {
				t.Fatal("grant")
			}
		}
		q.releaseLoot()
		if full {
			if len(p.Items) != 0 || w.FreeItemSlots() != 20 || l.Items[28] != nil {
				t.Fatal("full", len(p.Items), w.FreeItemSlots())
			}
		} else {
			if len(p.Items) != 2 || w.FreeItemSlots() != 18 {
				t.Fatal("capacity indexed by draw", len(p.Items), w.FreeItemSlots())
			}
			for i, h := range p.Items {
				owned, ok := w.items.Lookup(h)
				if !ok || owned.Owner != actor || owned.Item != l.Items[i+8] || q.rewards.owners[0].items[i].slot != i+8 {
					t.Fatal("ownership", i)
				}
			}
		}
	}
}

func TestBattleDirectDrops(t *testing.T) {
	q, _ := skillAttackFixture(t, 1, "")
	w, err := NewWorld(q.data, Capacity{Connections: 1, Pets: 1, NPCs: 1, Objects: 2, Items: 5, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	spawn := &BattleSpawn{}
	for i := 8; i < 12; i++ {
		var ok bool
		spawn.Items[i], ok = w.items.Acquire(OwnedItem{Slot: i, Item: &character.Item{}})
		if !ok {
			t.Fatal(i)
		}
	}
	last := spawn.Items[11]
	q.roll = func(lo, hi int) int { return hi }
	if !q.collectLoot(spawn, true) || q.loot.assigned[0][2] != last || len(q.loot.pool) != 0 || w.FreeItemSlots() != 1 {
		t.Fatal("direct")
	}
	if !q.DetachPlayer(1) || w.FreeItemSlots() != 4 {
		t.Fatal("detached", w.FreeItemSlots())
	}
}
