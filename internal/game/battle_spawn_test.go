package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestBattleSpawnPool(t *testing.T) {
	d := worldData()
	d.Enemies = &resource.Enemies{Enemies: make([]resource.Enemy, 1), Bases: make([]resource.EnemyBase, 1)}
	def := &d.Enemies.Enemies[0]
	def.Names[0] = "boss|9"
	def.Fields = [46]int32{2: 5, 3: 5, 6: 50, 7: -1, 9: 4, 11: 77, 21: 100, 31: 77, 36: 1000, 42: 1, 45: 300}
	base := &d.Enemies.Bases[0]
	base.Name = "test"
	base.Fields = [45]int32{1: 100, 2: 2, 3: 7, 14: 100, 29: 10000, 30: -1}
	d.Items = &resource.Items{Index: map[int32]int{77: 0}, Templates: make([]resource.Template, 1)}
	d.Items.Templates[0].Fields[0] = 77
	w, err := NewWorld(d, Capacity{Connections: 1, Pets: 1, NPCs: 2, Objects: 3, Items: 3, Battles: 2})
	if err != nil {
		t.Fatal(err)
	}
	occupied, _ := w.npcs.Acquire(NPC{})
	g := character.PetFactory{Data: d, Config: config.Primary{"petdropbpmax": "0"}, Identity: character.NewGenerator(3)}
	var calls [][2]int
	roll := func(lo, hi int) int {
		calls = append(calls, [2]int{lo, hi})
		if lo == 90 {
			return 100
		}
		if hi == 999999 {
			return 1
		}
		return lo
	}
	h, _ := w.AcquireBattle(100, roll)
	b, _ := w.Battle(h)
	b.Type, b.SideKind[1] = 1, 1
	f := emptyWave()
	f.Available = true
	f.Enemies[0], f.Enemies[1], f.Positions[0], f.Positions[1] = 0, 0, 3, 4
	now := time.Unix(1790000000, 0)
	result, code := w.SpawnWave(h, g, f, now, WaveEntry{})
	if code != 0 || result.Count != 1 || result.MaximumLevel != 5 || len(calls) != 16 || calls[0] != [2]int{5, 10} || calls[11] != [2]int{90, 110} {
		t.Fatal(result, code, calls)
	}
	a := &b.AtPosition(13).Actor
	if a.Number == occupied.Number() || a.Spawn.Experience != 33 || a.Enemy.Weapon != 4 || a.AI != 50 || a.Spawn.Talk != 300 || !a.TwoActions || a.Enemy.HP != a.Values[0] || a.Elements[0] != 100 || a.Tribe != 7 {
		t.Fatal(a)
	}
	w.TickNPCs(101, nil)
	spawn := a.Spawn
	for _, slot := range []int{8, 23} {
		item, ok := w.Item(spawn.Items[slot])
		if !ok || item.Item.Fields[0] != 77 || item.Item.Fields[67] != 100 {
			t.Fatal(slot, item)
		}
	}
	if !w.ReleaseBattle(h) {
		t.Fatal("release")
	}
	if _, ok := w.npcs.Lookup(spawn.Slot); ok {
		t.Fatal("enemy retained")
	}
	if _, ok := w.Item(spawn.Items[8]); ok {
		t.Fatal("item retained")
	}
	if _, ok := w.npcs.Lookup(occupied); !ok {
		t.Fatal("other NPC lost")
	}
	h, _ = w.AcquireBattle(105, roll)
	b, _ = w.Battle(h)
	b.Type, b.SideKind[1] = 1, 1
	def.Fields[41], def.Fields[8] = 1, 5
	f.Level, f.LevelRange = 20, 3
	result, code = w.SpawnWave(h, g, f, now, WaveEntry{Next: true})
	if code != 0 || result.Count != 1 || result.MaximumLevel != 24 || b.AccountingMode != 1 {
		t.Fatal(result, code)
	}
	if !w.ReleaseBattle(h) {
		t.Fatal("release second")
	}
}
