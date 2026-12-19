package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestBattleWorkspace(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 2, Pets: 1, Items: 2, Objects: 2, Battles: 2})
	if err != nil {
		t.Fatal(err)
	}
	roll := func(lo, hi int) int { return lo }
	h1, ok := w.AcquireBattle(123, roll)
	h2, ok2 := w.AcquireBattle(456, roll)
	if _, extra := w.AcquireBattle(0, roll); !ok || !ok2 || extra {
		t.Fatal("capacity")
	}
	a, _ := w.Battle(h1)
	b, _ := w.Battle(h2)
	if a.Number == b.Number || a.Now != 123 || b.Now != 456 || a.AttackCount(39) != a.Target(-1) || a.AttackCount(40) != a.Target(0) || a.AttackCount(41) != a.Target(1) {
		t.Fatal("workspace overlap")
	}
	if a.AttackCount(42) != nil || a.AttackCount(-1) != nil || a.Target(-2) != nil || a.Target(80) != nil {
		t.Fatal("bounds")
	}
	*a.AttackCount(0) = 9
	*a.Target(79) = 19
	a.Output.Append("action")
	a.Deferred.Append("pending")
	a.Transcript.Append("log")
	if *b.AttackCount(0) != 1 || *b.Target(79) != -1 || len(b.Output)+len(b.Deferred)+len(b.Transcript) != 0 {
		t.Fatal("cross battle mutation")
	}
	a.ResetWorkspace()
	if *a.AttackCount(0) != 1 || *a.Target(79) != -1 || string(a.Output) != "action" || string(a.Transcript) != "log" || string(a.Deferred) != "pending" {
		t.Fatal("reset")
	}
	if !w.ReleaseBattle(h1) || w.ReleaseBattle(h1) {
		t.Fatal("release")
	}
	h3, ok := w.AcquireBattle(789, roll)
	c, _ := w.Battle(h3)
	if _, stale := w.Battle(h1); !ok || stale || h3.Number() != h1.Number() || c.Now != 789 || len(c.Output)+len(c.Deferred)+len(c.Transcript) != 0 {
		t.Fatal("reuse")
	}
	if !c.Output.Append(strings.Repeat("x", battleBufferSize-3)) || c.Output.Append("xx") {
		t.Fatal("append capacity")
	}
	c.Output.Reward("甲")
	if len(c.Output) != battleBufferSize-3 {
		t.Fatal("split UTF-8")
	}
	c.Output.Reward("12")
	if len(c.Output) != battleBufferSize-1 {
		t.Fatal("reward limit")
	}
}

func TestBattleEquipmentView(t *testing.T) {
	l := &character.Login{State: character.State{WhichType: 1, Level: 10, Name: "a"}, Items: make([]*character.Item, 8)}
	first := &character.Item{Enabled: true, Fields: [79]int32{3: 7, 45: 4, 46: 20, 47: 10, 65: 1}}
	second := &character.Item{Enabled: true, Fields: [79]int32{3: 4, 45: 4, 46: 10, 47: 10, 65: 1}}
	l.Items[2], l.Items[3] = first, second
	original := [2]character.Item{*first, *second}
	v := PlayerBattleView(l)
	if v.Weapon != 4 || !v.Ranged(0, 0) {
		t.Fatal(v)
	}
	second.Enabled = false
	melee := PlayerBattleView(l)
	if melee.Weapon != -1 || melee.Ranged(0, 0) || !melee.Ranged(38, 0x30e12) || melee.Ranged(38, 0x30e13) || v.Weapon != 4 {
		t.Fatal(melee)
	}
	second.Enabled = true
	defs := &resource.Enemies{BaseIndex: map[int32]int{11: 0}, Bases: []resource.EnemyBase{{Style: 7}}}
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 10, 69: 11}}
	pv := PetBattleView(pet, defs)
	if pv.Weapon != 5 || !pv.Ranged(0, 0) {
		t.Fatal(pv)
	}
	var sides [2][10]BattleView
	sides[0][0], sides[1][0] = v, pv
	for _, tc := range []struct {
		independent bool
		luck        int32
		draw, want  int
	}{
		{false, 0, 11, 1}, {true, 0, 11, 2}, {false, 0, 15, 0}, {false, 5, 20, 0},
	} {
		sides[0][0].Luck = tc.luck
		calls := 0
		b := BattleRuntime{roll: func(lo, hi int) int {
			calls++
			if calls == 1 && lo == 10 && hi == 20 {
				return 10
			}
			if calls == 2 && lo == 0 && hi == 99 {
				return tc.draw
			}
			t.Fatal("unexpected draw", calls, lo, hi)
			return -1
		}}
		if got, ok := b.Surprise(l, sides, tc.independent); !ok || got != tc.want || calls != 2 || original != [2]character.Item{*first, *second} {
			t.Fatal(tc, got, calls)
		}
	}
}
