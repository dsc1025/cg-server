package game

import (
	"fmt"
	"testing"
)

func TestBattlePanicHit(t *testing.T) {
	for _, tc := range []struct {
		fp            int32
		choice, extra int
	}{
		{7, 1, 0}, {13, 1, 0}, {14, 0, 0}, {14, 1, 2}, {14, 2, 4}, {14, 3, 5},
	} {
		q, l := skillAttackFixture(t, 25, "DD:0 SR:100 CH:4")
		l.State.ForcePoint = tc.fp
		draws := 0
		q.roll = func(lo, hi int) int {
			if lo == 0 && hi == 4 {
				draws++
				return tc.choice
			}
			return physicalRoll(lo, hi)
		}
		if !q.physicalSkill(0, ReadBattleRules(nil)) {
			t.Fatal(tc)
		}
		flags := 1
		if tc.extra > 0 {
			flags |= 0x80000
		}
		want := fmt.Sprintf("SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f%X|6C|%X|FF|", flags, tc.extra)
		if string(q.Output) != want || l.State.ForcePoint != tc.fp-7 || tc.extra != 0 && q.AtPosition(10).Fields[64+tc.extra] != 4 || (tc.fp >= 14) != (draws == 1) {
			t.Fatal(tc, string(q.Output), l.State.ForcePoint, draws)
		}
	}
}

func TestPanicResistance(t *testing.T) {
	for mode, want := range []int32{2560, 3700, 4560, 5700, 3648, 4560, 4560, 5700} {
		if got := panicChance(5700, 20, 20, uint32(mode)); got != want {
			t.Fatal(mode, got, want)
		}
	}
}
