package game

import "testing"

func TestBattleBarrierScene(t *testing.T) {
	q, l := skillAttackFixture(t, 2602, "AN:2 AM:1 AR:1")
	q.AtPosition(0).Actor.Commands[0].Target = 41
	q.Animation = 3
	if !q.barrierSkill(0) || q.barriers[1] != (battleBarrier{100, 3}) || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|1|" {
		t.Fatal(q.barriers, l.State.ForcePoint, string(q.Output))
	}
	q.Markers = [2]int32{21, 1}
	for i := 0; i < 3; i++ {
		q.Scene(q.data, 0, i == 1)
		snapshot, ok := q.Snapshot(0, q.data.Enemies)
		blocked, valid := q.barrier(0, 10)
		if !ok || !valid || blocked != (i < 2) || snapshot.Markers[0] != 0 || (snapshot.Markers[1] == 100) != (i < 2) {
			t.Fatal(i, snapshot.Markers, blocked)
		}
	}
}

func TestBattleCure(t *testing.T) {
	q, l := skillAttackFixture(t, 49, "SR:50")
	e := q.AtPosition(10)
	e.Fields[63], e.Fields[65], e.Fields[70], e.Fields[71] = 2, 3, 4, 5
	for _, tc := range []struct {
		draw             int
		state, remaining int32
		report           string
	}{
		{50, 0, 3, "0"}, {49, 2, 3, "10000000"}, {49, 0, 0, "80000"}, {49, 0, 0, "0"},
	} {
		q.Output = nil
		q.roll = func(lo, hi int) int {
			if lo != 0 || hi != 99 {
				t.Fatal(lo, hi)
			}
			return tc.draw
		}
		e.Actor.TypeState = tc.state
		if !q.cureSkill(0) || e.Fields[65] != tc.remaining || e.Fields[63] != 2 || e.Fields[71] != 5 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f"+tc.report+"|FF|" {
			t.Fatal(tc, e.Fields, string(q.Output))
		}
	}
	if e.Fields[70] != 0 || l.State.ForcePoint != 22 {
		t.Fatal(e.Fields, l.State.ForcePoint)
	}
	q.barriers[1] = battleBarrier{101, 2}
	q.data.Skills.Techs[1].Text[2] = "AR:1"
	q.Output = nil
	if !q.cureSkill(0) || l.State.ForcePoint != 22 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|" {
		t.Fatal(l.State.ForcePoint, string(q.Output))
	}
}
