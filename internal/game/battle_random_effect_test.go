package game

import "testing"

func TestBattleRandomBranches(t *testing.T) {
	q, _ := skillAttackFixture(t, 66, "P1:30 O1:3 A1:2 N1:4 P2:40 O2:4 A2:6 N2:5 TU:8 N3:7 N4:12")
	for draw, want := range map[int]randomBattleEffect{
		29: {3, 2, 4, 7, 8}, 30: {4, 6, 5, 12, 8}, 69: {4, 6, 5, 12, 8}, 70: {effect: 14, update: 8},
	} {
		calls := 0
		q.roll = func(lo, hi int) int { calls++; return draw }
		if got, ok := q.rollEffect(&q.AtPosition(0).Actor); !ok || got != want || calls != 1 {
			t.Fatal(draw, got, calls)
		}
	}
}
func TestBattleRandomConditions(t *testing.T) {
	q, _ := skillAttackFixture(t, 66, "")
	e := q.AtPosition(10)
	draws, mt := 0, 0
	q.roll = func(lo, hi int) int { draws++; return hi }
	q.selection = func() uint32 { mt++; return 1 }
	for _, id := range []int{3, 4, 5, 10, 10, 6, 6} {
		if !q.randomConditions(0, 10, randomBattleEffect{effect: id, turns: 4, amount: 20}) {
			t.Fatal(id)
		}
	}
	if draws != 1 || mt != 2 || e.afflicted() || e.Fields[44] != 4 || e.Fields[45] != 20 || string(q.Output) != "A|f80000|A|f0|A|f0|A|f80000|A|" {
		t.Fatal(draws, mt, string(q.Output), e.Fields)
	}
}
