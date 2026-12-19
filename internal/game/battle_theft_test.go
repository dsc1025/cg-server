package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestBattleExtortOnce(t *testing.T) {
	q, l := skillAttackFixture(t, 35, "")
	s := &l.State
	s.MainJob, s.JobAncestry, s.FameGetValue, s.Name = 2, 120, 20, "actor"
	d := &q.Entry(2).Actor
	d.Enemy.Level, d.Enemy.Name = 20, "enemy"
	q.notices.Messages = resource.Messages{751: "%s/%s/%d|", 749: "%s empty|"}
	calls := 0
	q.roll = func(lo, hi int) int { calls++; return 63 }
	for i := 0; i < 2; i++ {
		if !q.theftSkill(0, ReadBattleRules(nil)) {
			t.Fatal(i)
		}
	}
	if calls != 1 || s.Gold != 20 || s.Fame != 15 || s.FameGetValue != 5 || s.ForcePoint != 36 || string(q.Deferred) != "CHT|14|4|3|0|actor/enemy/20|CHT|14|4|3|0|enemy empty|" || !strings.Contains(string(q.Output), "dA|f80000|A|FF|") || !strings.HasSuffix(string(q.Output), "dA|f0|A|FF|") {
		t.Fatal(calls, s.Gold, s.Fame, s.ForcePoint, string(q.Deferred), string(q.Output))
	}
}

func TestBattleStealOwnership(t *testing.T) {
	q, l := skillAttackFixture(t, 64, "")
	w, err := NewWorld(q.data, Capacity{Connections: 1, Pets: 1, NPCs: 1, Objects: 2, Items: 2, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	var key character.Key
	actor, _ := w.players.Acquire(Actor{Key: key})
	p := &Presence{Actor: actor}
	w.byKey[key] = p
	l.State.CDKey, l.State.Registration = "", key.Registration
	l.State.MainJob, l.State.JobAncestry, l.State.FameGetValue = 2, 120, 20
	l.Items = make([]*character.Item, 30)
	l.State.ItemLimit = 30
	item := &character.Item{}
	item.Fields[11], item.Fields[63], item.Text[1] = 5, 1, "loot"
	h, acquired := w.items.Acquire(OwnedItem{Slot: 23, Item: item})
	if !acquired {
		t.Fatal("missing enemy item")
	}
	spawn := &BattleSpawn{Talk: -1}
	spawn.Slot, _ = w.npcs.Acquire(NPC{})
	spawn.Items[23] = h
	q.Entry(2).Actor.Spawn = spawn
	q.notices.InventoryPage = func(int) int { return 1 }
	q.notices.ReceiveLoot = func(owner, slot int, source *BattleSpawn, index int) bool {
		return owner == 1 && w.TakeBattleItem(p, l, slot, source, index)
	}
	q.notices.Messages = resource.Messages{746: "%s/%s/%s|", 749: "empty %s|"}
	calls := 0
	q.roll = func(lo, hi int) int { calls++; return 47 }
	for i := 0; i < 2; i++ {
		if !q.theftSkill(0, ReadBattleRules(nil)) {
			t.Fatal(i)
		}
	}
	w.releaseSpawn(spawn)
	owned, ok := w.Item(h)
	if !ok || owned.Owner != actor || owned.Slot != 28 || l.Items[28] != item || len(p.Items) != 1 || p.Items[0] != h || calls != 1 || l.State.Fame != 15 || l.State.ForcePoint != 36 || !strings.Contains(string(q.Deferred), "/loot|") {
		t.Fatal(ok, owned, calls, l.State.Fame, l.State.ForcePoint, string(q.Deferred))
	}
}

func TestBattleTheftFailed(t *testing.T) {
	for _, action := range []int32{35, 64} {
		q, l := skillAttackFixture(t, action, "")
		l.State.MainJob, l.State.JobAncestry, l.State.FameGetValue = 2, 120, 20
		d := &q.Entry(2).Actor
		d.Enemy.Level = 50
		if action == 64 {
			pool, _ := NewSlots[OwnedItem](1, 1)
			d.Spawn = &BattleSpawn{Talk: -1}
			d.Spawn.Items[23], _ = pool.Acquire(OwnedItem{Item: &character.Item{}, Slot: 23})
			l.State.ItemLimit = 8
		}
		q.notices.Messages = resource.Messages{748: "blocked %s|", 750: "full|"}
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if l.State.Gold != 0 || l.State.Fame != 0 || l.State.ForcePoint != 43 || !strings.Contains(string(q.Transcript), "dA|f0|A|FF|") {
			t.Fatal(action, string(q.Transcript), l.State.ForcePoint)
		}
	}
	if stealRate(5, 6, true) != 2 || stealRate(5, 6, false) != 0 || stealRate(5, 5, true) != 56 || stealRate(10, 1, true) != 96 {
		t.Fatal("steal rate")
	}
}
