package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
)

func TestBattleAidRate(t *testing.T) {
	for _, tc := range []struct {
		category, band int
		grade, want    int32
	}{
		{0, 0, 1, 5000}, {1, 0, 5, 5400}, {2, 0, 12, 3300},
		{0, 1, 2, 5500}, {1, 2, 3, 6300}, {2, 3, 4, 6000}, {2, 4, 10, 8000},
	} {
		rate, ok := aidRate(tc.category, tc.band, tc.grade, -1, 3, 50, 50)
		if !ok || rate != tc.want {
			t.Fatal(tc, rate)
		}
	}
	for i, n := range []int32{0, 25, 26, 50, 51, 75, 76, 100} {
		if surgeryBand(n) != i/2+1 {
			t.Fatal(n)
		}
	}
	if rate, ok := aidRate(0, 1, 1, 50, 0, 40, 10); !ok || rate != 4996 {
		t.Fatal(rate)
	}
	if amount, ok := aidAmount(1, 1, 1000, 100, 150); !ok || amount != 1092 {
		t.Fatal(amount)
	}
}

func TestBattleAidTurn(t *testing.T) {
	for _, tc := range []struct {
		draw, hp int32
		result   string
	}{
		{5299, 100, "80000|28|"}, {5300, 65, "0|0|"},
	} {
		q, l := skillAttackFixture(t, 30, "RD:50 RN:0 AR:40")
		q.AtPosition(0).Actor.Commands[0].Target = 0
		l.State.HP, l.State.HaveSkillLimit, l.State.Power, l.State.MainJob = 65, 1, 50, 431
		l.Skills = []character.Skill{{Techs: []int32{100}, Sequence: 3}}
		q.roll = func(lo, hi int) int {
			if hi == 10000 {
				return int(tc.draw)
			}
			return physicalRoll(lo, hi)
		}
		r := ReadBattleRules(config.Primary{"nursejobs": "430,431"})
		if err := q.ExecuteTurn(123, q.data, r); err != nil {
			t.Fatal(err)
		}
		if l.State.HP != tc.hp || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|d0|"+tc.result+"FF|" {
			t.Fatal(tc, l.State.HP, l.State.ForcePoint, string(q.Transcript))
		}
	}
}

func TestBattleSurgery(t *testing.T) {
	for _, tc := range []struct {
		draws           []int
		injury, penalty int32
		result          string
	}{
		{[]int{7999}, 35, 0, "80000"},
		{[]int{8000, 2}, 80, 0, "0"},
		{[]int{8000, 1, 50}, 100, 0, "200000"},
		{[]int{8000, 1, 49}, 100, 1, "200002"},
	} {
		q, l := skillAttackFixture(t, 31, "RP4:80 RD4:0")
		a := &q.AtPosition(0).Actor
		a.Commands[0].Target = 0
		l.State.MainJob, l.State.Injury, l.State.Intelligence = 440, 80, 50
		l.Items = []*character.Item{{Fields: [79]int32{0: 0x4746}}}
		draws := tc.draws
		q.roll = func(lo, hi int) int {
			if len(draws) == 0 || lo != 1 || hi != 100 && hi != 10000 {
				t.Fatal(lo, hi)
			}
			n := draws[0]
			draws = draws[1:]
			return n
		}
		if !q.aidSkill(0, ReadBattleRules(nil)) || len(draws) != 0 || l.State.Injury != tc.injury || a.injuryDirty != (tc.injury != 80) || l.State.Penalty != tc.penalty || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|d0|"+tc.result+"|FF|" {
			t.Fatal(tc, l.State.Injury, l.State.Penalty, l.State.ForcePoint, string(q.Output))
		}
	}
}
