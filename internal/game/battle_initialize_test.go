package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
	"testing"
)

func TestBattleInitialization(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 2, Pets: 2, Items: 4, Objects: 2, Battles: 2})
	if err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct {
		kind, slot, draw int
		flags            uint32
		events           []int
	}{
		{0, 0, 0, 0, []int{1, 3}},
		{0, 0, 7, 0, []int{1, 1}},
		{0, 0, 50, 0, []int{1}},
		{0, 1, 50, 0, nil},
		{2, 0, 0, 0, nil},
		{0, 0, 0, 4, []int{1}},
	} {
		calls := 0
		h, ok := w.AcquireBattle(100, func(lo, hi int) int { calls++; return tc.draw })
		if !ok {
			t.Fatal("allocation")
		}
		b, _ := w.Battle(h)
		b.Type, b.SkillFlags, b.Initiator, b.SideKind[1] = tc.kind, tc.flags, 1, 1
		player := &character.Login{State: character.State{WhichType: 1, Level: 10, DataFlags1: 2}, Status: character.Status{LevelLimit: 40}}
		pet := &character.Pet{Fields: [73]int32{0: 3, 8: 10}}
		b.Insert(0, 0, BattleActor{Number: 1, Player: player})
		b.Insert(0, 0, BattleActor{Number: 2, Owner: 1, Pet: pet})
		b.Insert(1, tc.slot, BattleActor{Number: 3, Enemy: BattleView{Kind: 2, Level: 10}})
		b.HitCounts[0], b.HitCounts[5] = 2, 3
		var got []int
		note := func(n int) { got = append(got, n) }
		if !b.Initialize(BattleNotices{ExperienceLocked: note, PositionChanged: note}) || b.Initialize(BattleNotices{}) || !slices.Equal(got, tc.events) {
			t.Fatal(tc, got)
		}
		skip := tc.kind == 2 || tc.flags == 4
		if skip && calls != 0 || !skip && calls != 1 {
			t.Fatal("draws", tc, calls)
		}
		if tc.slot == 1 || tc.kind == 2 {
			if b.EnemyLevelTotal != 1 || b.Counters[1] != 1 || b.Entry(1).Fields[3] != 0 {
				t.Fatal("empty average")
			}
		} else if b.EnemyLevelTotal != 10 || b.Counters[1] != 10 || b.Entry(1).Fields[3] != 4 {
			t.Fatal("experience")
		}
		if !skip && tc.draw == 7 {
			if b.AtPosition(5) != b.Entry(1) || b.AtPosition(0) != b.Entry(2) || b.SideFlags[0] != 1 || b.HitCounts[0] != 3 || b.HitCounts[5] != 2 {
				t.Fatal("player pair")
			}
		} else if !skip && tc.draw == 0 {
			if b.AtPosition(15) != b.Entry(3) || b.SideFlags[1] != 1 || b.AtPosition(10) != nil {
				t.Fatal("enemy row")
			}
		} else if b.Surprised {
			t.Fatal("unexpected surprise")
		}
		w.ReleaseBattle(h)
	}
}

func TestBattleSeededDualCommands(t *testing.T) {
	b, d, _ := orderFixture(t, func(lo, hi int) int { return lo })
	var mt random.MT
	mt.Seed(1)
	var draws []int
	b.roll = func(lo, hi int) int {
		n := int(mt.Between(int32(lo), int32(hi)))
		draws = append(draws, n)
		return n
	}
	b.Markers[1] = 1
	a := &b.Entry(2).Actor
	a.AI, a.TwoActions = 7, true
	d.Enemies = &resource.Enemies{AI: map[int32]resource.AI{7: {
		{Condition: 0, Target: 0, Action: 7400, Parameter: 50},
		{Condition: 0, Target: 0, Action: 7300, Parameter: 99},
	}}}
	want := [2]resource.Command{{Action: 1, Target: 10, Tech: -1}, {Action: 4, Target: 10, Tech: -1}}
	if !b.EnemyCommands(0, d) || a.Commands != want || a.PreviousRule != 0 || b.Markers[1] != 0 || !slices.Equal(draws, []int{41, 99, 72}) {
		t.Fatal(a.Commands, a.PreviousRule, b.Markers, draws)
	}
}

func TestBattleInterleavedCommands(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 2, Pets: 1, Items: 4, Objects: 2, Battles: 2})
	if err != nil {
		t.Fatal(err)
	}
	ai := resource.AI{
		{Condition: 36, Target: 2, Action: 7400, Parameter: 99},
		{Condition: 0, Target: 0, Action: 7300, Parameter: 99},
	}
	d := &resource.Data{Enemies: &resource.Enemies{AI: map[int32]resource.AI{7: ai}}, Skills: &resource.Skills{}}
	var games [2]*BattleRuntime
	var draws [2][][2]int
	var weapons [2]*character.Item
	for i := range games {
		h, ok := w.AcquireBattle(100, func(lo, hi int) int {
			draws[i] = append(draws[i], [2]int{lo, hi})
			return lo
		})
		if !ok {
			t.Fatal("allocate")
		}
		b, _ := w.Battle(h)
		games[i] = b
		b.SideKind[1], b.Initiator, b.SkillFlags = 1, 2*i, 4
		weapons[i] = &character.Item{Enabled: true, Fields: [79]int32{3: 4}}
		l := &character.Login{State: character.State{WhichType: 1, HP: 30}, Items: []*character.Item{nil, nil, weapons[i]}}
		b.Insert(0, 0, BattleActor{Number: 2 * i, Player: l})
		b.Insert(1, 0, BattleActor{Number: 2*i + 1, Enemy: BattleView{Kind: 2, HP: 10}, AI: 7, TwoActions: true})
		if !b.Initialize(BattleNotices{}) {
			t.Fatal("initialize")
		}
	}
	for round := 1; round <= 3; round++ {
		for _, i := range []int{round % 2, 1 - round%2} {
			b := games[i]
			b.Round = int32(round)
			b.Now += 5
			e := b.Entry(2*i + 1)
			e.Fields[59], e.Fields[71] = int32(round), int32(2*round)
			weapons[i].Enabled = round != 2
			snap, ok := b.Snapshot(0, d.Enemies)
			if !ok || snap.Time != uint32(100+round*5) || snap.Members[1][0].Extra[0] != int32(round) || snap.Members[1][0].Extra[6] != int32(2*round) {
				t.Fatal("snapshot")
			}
			before := *weapons[i]
			if !b.EnemyCommands(0, d) || before != *weapons[i] {
				t.Fatal("equipment changed")
			}
			want := resource.Command{Target: 0, Tech: -1, Action: 1}
			rule := 0
			if round == 2 {
				want = resource.Command{Target: 10, Tech: -1, Action: 4}
				rule = 1
			}
			if e.Actor.PreviousRule != rule || e.Actor.Commands != [2]resource.Command{want, want} {
				t.Fatal(round, i, e.Actor.Commands, e.Actor.PreviousRule)
			}
		}
		if !slices.Equal(draws[0], draws[1]) {
			t.Fatal("draw mismatch", draws)
		}
	}
	want := [][2]int{{0, 99}, {10, 20}, {0, 99}, {10, 20}, {0, 99}, {0, 99}, {0, 99}, {10, 20}, {0, 99}, {10, 20}}
	if !slices.Equal(draws[0], want) {
		t.Fatal(draws)
	}
}
