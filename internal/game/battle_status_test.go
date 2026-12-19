package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleStatusResistance(t *testing.T) {
	for _, tc := range []struct {
		mode          uint32
		chance, turns int32
	}{
		{0, 4000, 2}, {1, 6000, 2}, {2, 6000, 4}, {3, 8000, 4}, {4, 4800, 2},
	} {
		n, turns := statusResistance(80, 4, 25, 20, -50, tc.mode)
		if n != tc.chance || turns != tc.turns {
			t.Fatal(tc, n, turns)
		}
	}
	if _, turns := statusResistance(100, 5, 0, 0, -100, 0); turns != 0 {
		t.Fatal(turns)
	}
	q, _ := skillAttackFixture(t, 48, "SR:80 CH:4")
	s := q.data.Skills
	s.Techs[1].Fields[2] = 13
	s.Techs[1].Text[2] = "PO:20 AC:-50"
	d := &q.AtPosition(10).Actor
	d.enemyTechs[9] = 101
	d.resistances[0] = 25
	q.data.Skills.Techs[0].Fields[2] = 32
	s.SkillIndex = map[int32]int{32: 0}
	s.Skills[0].Fields[0] = 32
	draw := 4000
	q.roll = func(lo, hi int) int {
		if lo != 0 || hi != 9999 {
			t.Fatal(lo, hi)
		}
		return draw
	}
	for _, want := range []string{"0", "80000", "0", "10000000"} {
		q.Output = nil
		if want == "10000000" {
			d.TypeState = 2
		}
		if !q.statusSkill(0, ReadBattleRules(nil)) || string(q.Output) != "SKL|sC84|f7|i49|l1E|pFFFFFFFF|0|a0|A|f"+want+"|FF|" {
			t.Fatal(want, string(q.Output))
		}
		draw = 3999
	}
	if q.AtPosition(10).Fields[65] != 2 {
		t.Fatal(q.AtPosition(10).Fields)
	}
}

func TestBattleStatusSleepTurn(t *testing.T) {
	q, l := skillAttackFixture(t, 48, "SR:100 CH:2 MD:255")
	q.AtPosition(10).Actor.Commands[0].Action = 1
	random := 0
	q.roll = func(lo, hi int) int {
		if lo == 0 && hi == 5 {
			random++
			return 1
		}
		return physicalRoll(lo, hi)
	}
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if random != 1 || q.AtPosition(10).Fields[66] != 1 || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|sCE8|f7|i49|l1E|pFFFFFFFF|0|a0|A|f80000|FF|" {
		t.Fatal(random, q.AtPosition(10).Fields, l.State.ForcePoint, string(q.Transcript))
	}
}

func TestBattleSealPet(t *testing.T) {
	q, _ := skillAttackFixture(t, 48, "")
	p := &character.Pet{}
	p.Fields[0], p.Fields[9], p.Skills[2] = 3, 10, 100
	q.data.Skills.Skills[0].Fields[2] = 3
	if _, code := q.Insert(0, 0, BattleActor{Pet: p, Number: 3, Owner: 1}); code != 0 {
		t.Fatal(code)
	}
	e := q.AtPosition(5)
	e.Actor.Commands[0] = resource.Command{Action: 48, Tech: 100, Target: 10}
	if hit, ok := q.sealTarget(5, 1, false); !hit || !ok || e.Fields[70] != 4 || e.Actor.Commands[0].Action != 0 {
		t.Fatal(hit, ok, e.Fields, e.Actor.Commands)
	}
}

func TestBattleSealSelection(t *testing.T) {
	q, l := skillAttackFixture(t, 48, "")
	s := q.data.Skills
	s.Skills[0].Fields[2] = 1
	l.Skills = []character.Skill{{ID: 73}, {ID: 9}, {ID: 9}, {ID: 74}, {ID: 9}, {ID: 9}}
	draws := 0
	q.roll = func(lo, hi int) int {
		if lo != 1 || hi != 20 {
			t.Fatal(lo, hi)
		}
		draws++
		return 1
	}
	e := q.AtPosition(0)
	if hit, ok := q.sealTarget(0, 2, false); !ok || !hit || e.Fields[70] != 6 || e.Fields[6] != 2 || e.Actor.Commands[0].Tech != -1 || e.Actor.Commands[0].Action != 0 || draws != 3 {
		t.Fatal(hit, ok, e.Fields, e.Actor.Commands, draws)
	}
	var ai resource.AI
	for i := range ai {
		ai[i].Condition = -1
	}
	ai[6].Condition = 0
	q.data.Enemies = &resource.Enemies{AI: map[int32]resource.AI{0: ai}}
	if hit, ok := q.sealTarget(10, 1, false); !ok || !hit || q.AtPosition(10).Fields[70] != 7 || draws != 4 {
		t.Fatal(hit, ok, q.AtPosition(10).Fields, draws)
	}
}
