package game

import (
	"slices"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleWeaponTargets(t *testing.T) {
	q, draws := targetFixture(t, 1, 2, 3, 4, 5, 6, 7, 8, 9)
	for _, tc := range []struct {
		actor, target, weapon, count, status int
		want                                 []int
	}{
		{0, 10, 4, 3, 1, []int{10, 10, 10}},
		{0, 10, 4, 41, -2, nil},
		{0, 10, 5, 1, 1, []int{10, 15}},
		{10, 15, 5, 1, 1, []int{15}},
		{10, 10, 5, 1, 1, []int{15}},
		{0, 11, 6, 1, 1, []int{13, 11, 10, 12, 14}},
		{10, 16, 6, 1, 1, []int{19, 17, 15, 16, 18}},
		{17, 10, 6, 1, 1, []int{13, 11, 10, 12, 14}},
		{0, 15, 1, 1, 2, nil},
	} {
		hits, status := q.weather(tc.actor, tc.target, tc.weapon, tc.count)
		if status != tc.status || !slices.Equal(hits, tc.want) {
			t.Fatal(tc, status, hits)
		}
	}
	if len(*draws) != 0 {
		t.Fatal(*draws)
	}
	q.AtPosition(0).Actor.Commands[0].Action = 4002
	hits, ok := q.magic(0, 10)
	if !ok || !slices.Equal(hits, []int{13, 11, 10, 12, 14, 18, 16, 15, 17, 19}) {
		t.Fatal(hits)
	}
	q.AtPosition(0).Actor.Commands[0].Action = 4
	q.AtPosition(10).Actor.Flags = 1
	q.AtPosition(15).reset()
	if got, status := q.weather(0, 10, 5, 1); status != 1 || !slices.Equal(got, []int{11, 16}) || len(*draws) != 2 {
		t.Fatal(got, *draws)
	}
	if got, ok := q.magic(0, 0); !ok || !slices.Equal(got, []int{13, 11, 12, 14}) || len(*draws) != 4 {
		t.Fatal(got, *draws)
	}
	if q.collateral(0, 1, 0) != 13 || q.collateral(0, 1, 2) != -1 || q.collateral(0, 1, 5) != -2 {
		t.Fatal("collateral")
	}
}

func TestBattleSweepCombo(t *testing.T) {
	q, draws := targetFixture(t, 1, 2, 3, 4, 5, 6, 7, 8, 9)
	calls := 0
	q.selection = func() uint32 { calls++; return 0xffffffff }
	if hits, ok := q.sweep(0, 15, 10, true); !ok || !slices.Equal(hits, []int{15, 12, 16, 11, 17, 13}) || calls != 1 {
		t.Fatal(hits, calls)
	}
	if hits, ok := q.sweep(10, 10, 3, false); !ok || !slices.Equal(hits, []int{17, 11, 16}) || calls != 2 {
		t.Fatal(hits, calls)
	}
	if _, ok := q.combo(0, 10, 4); ok {
		t.Fatal("not a combo")
	}
	q.AtPosition(0).Actor.Commands[0].Action = 24
	if hits, ok := q.combo(0, 10, 4); !ok || !slices.Equal(hits, []int{10, 19, 10, 19}) || calls != 4 || len(*draws) != 3 {
		t.Fatal(hits, calls, *draws)
	}
	if hits, ok := q.repeat(11, 45, false); !ok || len(hits) != 40 || hits[39] != 11 {
		t.Fatal(hits)
	}
}

func TestBattleRandomEffect(t *testing.T) {
	q, draws := targetFixture(t, 1)
	q.AtPosition(10).Fields[44] = 1
	q.AtPosition(11).Fields[44] = 1
	if pos, ok := q.randomEffect(0, 3, 6); !ok || pos != 11 || !slices.Equal(*draws, [][2]int{{0, -1}}) {
		t.Fatal(pos, *draws)
	}
	for mode, want := range []int{10, 10, 41, 0, 40, 42, -1} {
		if pos, ok := q.randomEffect(10, mode, 2); !ok || pos != want {
			t.Fatal(mode, pos)
		}
	}
	if pos, ok := q.randomEffect(0, 1, 8); !ok || pos != -1 {
		t.Fatal("no pet", pos)
	}
	pet := &character.Pet{}
	pet.Fields[0], pet.Fields[9] = 3, 50
	q.Insert(0, 0, BattleActor{Number: 3, Pet: pet, Owner: 1})
	if pos, ok := q.randomEffect(0, 1, 8); !ok || pos != 5 {
		t.Fatal("pet", pos)
	}
}

func TestBattleRandomRowPlan(t *testing.T) {
	q, _ := targetFixture(t, 5, 6)
	q.AtPosition(0).Actor.Commands[0] = resource.Command{Action: 66, Tech: -1, Target: 41}
	q.HitCounts[0], q.HitCounts[5], q.HitCounts[10] = 1, 2, 3
	for _, pos := range []int{0, 10, 15, 16} {
		q.Order = append(q.Order, BattleAction{Number: q.AtPosition(pos).Actor.Number, Position: pos % 10, Side: pos / 10})
	}
	if count, ok := q.randomPositions(0, 41); !ok || count != 2 || string(q.Output) != "A|10|" || q.AtPosition(15).Actor.Number != 2 || q.AtPosition(11).Actor.Number != 16 || q.HitCounts[0] != 2 || q.HitCounts[10] != 3 {
		t.Fatal(count, string(q.Output), q.HitCounts)
	}
	for _, step := range q.Order {
		if q.AtPosition(step.position()).Actor.Number != step.Number {
			t.Fatal("order", step)
		}
	}
}

func TestBattleTargetMount(t *testing.T) {
	q, _ := targetFixture(t, 5)
	e := q.AtPosition(0)
	p := &character.Pet{}
	p.Fields[0], p.Fields[9] = 3, 10
	e.Actor.Mount = &BattleActor{Number: 99, Pet: p, Owner: 1, State: 3}
	if !q.present(0, false) || q.positionOf(99) != 0 || q.effectsEntry(0) != &q.Roster[0][5] {
		t.Fatal("mount")
	}
	p.Flags = 1
	if q.present(0, false) || !q.present(0, true) {
		t.Fatal("mount death")
	}
}
