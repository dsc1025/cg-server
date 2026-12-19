package game

import (
	"strings"
	"testing"
)

func TestBattleTreatmentTurn(t *testing.T) {
	for _, seconds := range []int32{0, 200} {
		q, l := skillAttackFixture(t, 3000, "")
		l.State.FeverHaveTime = seconds
		l.State.BaseImageNumber = 0x123
		a := &q.Entry(1).Actor
		a.treatmentImage = 0xabc
		a.TreatedElement = 3
		a.Commands[0].Target = 1
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		out := string(q.Transcript)
		if seconds == 0 {
			if strings.Contains(out, "REB|") || strings.Contains(out, "BST|") {
				t.Fatal(out)
			}
		} else if !strings.Contains(out, "REB|a0|f80000|gABC|a3|BST|a0|t64|REB|a0|f0|g123|") || l.State.FeverHaveTime != 100 {
			t.Fatal(out, l.State.FeverHaveTime)
		}
		if a.TypeState != 0 || l.State.BaseImageNumber != 0x123 {
			t.Fatal(a.TypeState, l.State.BaseImageNumber)
		}
	}
}

func TestBattleTreatmentHitCosts(t *testing.T) {
	q, l := skillAttackFixture(t, 3000, "")
	a := &q.Entry(1).Actor
	a.Treatment = 1
	q.data.Progression.Battle = [][20]int32{{0: 4, 8: 6, 10: 8}}
	l.State.FeverHaveTime = 18
	q.HitCounts[0] = 2
	if !q.toggleTreatment(0, a, true) || q.HitCounts[0] != 0 {
		t.Fatal(q.HitCounts)
	}
	q.HitCounts[0] = 3
	if !q.finishTreatment(0, 3000) || q.PositionCounts[0] != 1 || l.State.FeverHaveTime != 14 {
		t.Fatal(string(q.Output))
	}
	if off, ok := q.endTreatments(); !ok || off || a.TypeState != 1 {
		t.Fatal(off, ok, a.TypeState)
	}
	q.PositionCounts[0] = 0
	if !q.finishTreatment(0, 4) || q.PositionCounts[0] != 1 || l.State.FeverHaveTime != 0 || !strings.HasSuffix(string(q.Output), "BST|a0|t6|BST|a0|t8|") {
		t.Fatal(string(q.Output))
	}
	if off, ok := q.endTreatments(); !ok || !off || a.TypeState != 0 || q.PositionCounts[0] != 0 {
		t.Fatal(off, ok, a.TypeState)
	}
}
