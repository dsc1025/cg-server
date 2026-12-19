package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleBanish(t *testing.T) {
	for _, tc := range []struct {
		state          int32
		options, flags string
		draws          int
		exit           bool
	}{
		{0, "SR:100", "80001", 1, true}, {0, "SR:99", "1", 1, false}, {1, "SR:100", "1", 0, false}, {2, "SR:100", "10000001", 0, false},
	} {
		q, l := skillAttackFixture(t, 2601, tc.options)
		d := &q.AtPosition(10).Actor
		d.TypeState = tc.state
		draws := 0
		q.roll = func(lo, hi int) int {
			if lo == 0 && hi == 99 {
				draws++
			}
			return hi
		}
		if !q.banish(0) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|a0|dA|f"+tc.flags+"|FF|" || l.State.ForcePoint != 43 || q.HitCounts[10] != 1 || (d.State == 6) != tc.exit || draws != tc.draws {
			t.Fatal(tc, string(q.Output), d.State, draws)
		}
	}
}
func TestBattleForcedExit(t *testing.T) {
	q, l := skillAttackFixture(t, 2601, "SR:100")
	p := &character.Pet{}
	p.Fields[70] = 1
	pet := BattleActor{Pet: p, Owner: 1, Number: 3}
	l.State.DefaultPet = 0
	if !q.forceExit(&BattleEntry{Actor: pet}) || p.Fields[70] != 0 || l.State.DefaultPet != -1 {
		t.Fatal("pet exit")
	}
	e := q.AtPosition(0)
	e.Actor.Mount = &pet
	l.State.WhichType = 1
	q.data.Travel.Points = resource.LoginPoints{-1: {{0, 1000, 1, 2}}}
	if !q.forceExit(e) || pet.State != 6 || e.Actor.State != 6 || e.Actor.FlyTo == nil || e.Actor.FlyTo[1] != 1000 {
		t.Fatal("rider exit", e.Actor.FlyTo)
	}
}
