package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func skillGainFixture(t *testing.T) (battleTargets, *character.Login) {
	t.Helper()
	q, l := skillAttackFixture(t, 29, "SR:99")
	q.SkillFlags = 0
	q.Entry(1).Fields[3] &^= 4
	d := q.data.Skills
	d.JobIndex = map[int32]int{0: 0}
	d.Experience = map[int32][]int32{0: {0, 100, 300, 600}}
	d.Skills[0].Fields[3], d.Skills[0].Fields[11] = 3, 1000
	d.Techs[0].Fields[3] = 1
	l.Skills = []character.Skill{{ID: 9, Level: 1}}
	return q, l
}
func TestBattleSkillGain(t *testing.T) {
	for _, tc := range []struct {
		name                   string
		fp, kind               int32
		flags                  uint32
		lock, rate, gain, cost int32
	}{
		{"miss", 50, 1, 0, 0, 99, 10, 7}, {"hit", 50, 1, 0, 0, 100, 10, 7}, {"short", 6, 1, 0, 0, 100, 0, 0}, {"duel", 50, 2, 0, 0, 100, 0, 7}, {"map", 50, 1, 4, 0, 100, 0, 7}, {"level", 50, 1, 0, 4, 100, 0, 7},
	} {
		q, l := skillGainFixture(t)
		q.Type, q.SkillFlags = int(tc.kind), tc.flags
		e := q.Entry(1)
		e.Fields[3] = tc.lock
		l.State.ForcePoint = tc.fp
		if tc.rate == 100 {
			q.data.Skills.Techs[0].Text[2] = "SR:100"
		}
		if !q.chanceSkill(0) || l.State.ForcePoint != tc.fp-tc.cost || l.Skills[0].Experience != tc.gain || e.Actor.SkillExperience != tc.gain || e.Fields[11] != tc.gain {
			t.Fatal(tc.name, l.State.ForcePoint, l.Skills[0], e.Fields[11])
		}
	}
}
func TestBattleSkillLevelTurn(t *testing.T) {
	q, l := skillGainFixture(t)
	l.Skills[0].Experience = 99
	l.State.Charm = 100
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if l.Skills[0].Level != 2 || l.Skills[0].Experience != 109 || l.State.Charm != 100 || q.Entry(1).Fields[41] != 1 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|dA|0|FF|SUP|0|FF|" {
		t.Fatal(l.Skills[0], string(q.Transcript))
	}
}
func TestBattleSkillCap(t *testing.T) {
	q, l := skillGainFixture(t)
	l.State.DataFlags1 = 2
	l.Skills[0].Level, l.Skills[0].Experience = 2, 299
	rate := int32(2)
	q.notices.SkillRate = &rate
	q.notices.SkillFever = func(number int, now int32) bool { return true }
	q.data.Skills.Skills[0].Fields[17] = 150
	var ids []int32
	q.notices.SkillMessage = func(number int, id, total, experience int32) {
		ids = append(ids, id)
		if id == 724 && (total != 30 || experience != 329) {
			t.Fatal(total, experience)
		}
	}
	if !q.chanceSkill(0) || !q.chanceSkill(0) || l.Skills[0].Level != 3 || l.Skills[0].Experience != 300 || len(ids) != 2 || ids[0] != 724 || ids[1] != 725 || l.State.Charm != 1 {
		t.Fatal(l.Skills[0], ids)
	}
}
func TestBattleSkillRounding(t *testing.T) {
	for _, tc := range []struct{ level, want int32 }{{2, 1}, {3, 0}} {
		q, l := skillGainFixture(t)
		q.data.Skills.Skills[0].Fields[3] = 4
		q.data.Skills.Skills[0].Fields[11] = 999
		l.Skills[0].Level = tc.level
		if !q.chanceSkill(0) || l.Skills[0].Experience != tc.want {
			t.Fatal(tc, l.Skills[0])
		}
	}
}

func TestBattlePassiveOnce(t *testing.T) {
	q, l := skillGainFixture(t)
	q.data.Skills.Passive = []int32{9}
	if !q.passiveExperience(0, 0) || !q.passiveExperience(0, 0) || l.Skills[0].Experience != 10 || l.State.ForcePoint != 50 {
		t.Fatal(l.Skills[0], l.State.ForcePoint)
	}
}
func TestBattleRidingGain(t *testing.T) {
	q, l := skillGainFixture(t)
	q.data.Skills.SkillIndex[1009] = 0
	q.data.Skills.Skills[0].Fields[0] = 1009
	l.Skills[0].ID = 1009
	q.notices.RidingTurn = func(n int) bool { return n == 1 }
	q.notices.SkillFever = func(n int, now int32) bool { return true }
	if !q.ridingExperience() || l.Skills[0].Experience != 20 || q.Entry(1).Fields[11] != 20 {
		t.Fatal(l.Skills[0])
	}
}
func TestBattleEscapeGain(t *testing.T) {
	q, l := skillGainFixture(t)
	q.data.Skills.SkillIndex[1008] = 0
	q.data.Skills.Skills[0].Fields[0] = 1008
	l.Skills[0].ID = 1008
	q.roll = func(lo, hi int) int { return lo }
	if !q.escape(0, q.data) || l.Skills[0].Experience != 10 || l.State.ForcePoint != 50 {
		t.Fatal(l.Skills[0], string(q.Output))
	}
}
