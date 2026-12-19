package game

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func riderBreakFixture(t *testing.T, skill int32) (battleTargets, *character.Login, *character.Pet) {
	t.Helper()
	q, l := skillAttackFixture(t, 2508, "")
	q.data.Skills.Techs[0].Fields[2] = skill
	r := &q.Entry(1).Actor
	p := &character.Pet{}
	p.Fields[0], p.Fields[1], p.Fields[8], p.Fields[9], p.Fields[10], p.Fields[51] = 3, 17, 15, 60, 20, 5000
	p.Text[1] = "p|et"
	p.BeforeInjury.Values = [7]int32{80, 30, 100, 30, 80, 160, 95}
	p.Status = p.BeforeInjury
	l.Pets = map[int]*character.Pet{0: p}
	l.Items = make([]*character.Item, 8)
	l.Items[7] = &character.Item{Enabled: true}
	l.Items[7].Fields[0], l.Items[7].Fields[3] = 0x24b9, 22
	l.State.DefaultPet = 0
	r.Mount = &BattleActor{Number: 3, Owner: r.Number, Pet: p, State: 3, Commands: [2]resource.Command{r.Commands[0]}}
	q.Roster[0][5].Fields[0] = 105
	if !q.BeginRiding(r, q.data, 60, 20) {
		t.Fatal("mount")
	}
	return q, l, p
}

func TestBattleRidingCleanup(t *testing.T) {
	for _, reason := range []string{"saddle", "hp", "expiry"} {
		q, l, _ := riderBreakFixture(t, 261)
		r := &q.Entry(1).Actor
		q.notices.RidingExpired = func(int) bool { return true }
		switch reason {
		case "saddle":
			l.Items[7] = nil
		case "hp":
			r.Mount.riding.current[0] = 0
		case "expiry":
			if !q.cleanupRiding(false) || r.Mount == nil {
				t.Fatal("early expiry")
			}
		}
		if !q.cleanupRiding(reason == "expiry") || r.Mount != nil || q.Entry(3) == nil || !strings.HasPrefix(string(q.Output), "RID|0|a0|d5|f80000|") {
			t.Fatal(reason, string(q.Output))
		}
	}
}

func TestBattleMountThenBreak(t *testing.T) {
	q, l, p := riderBreakFixture(t, 261)
	r := &q.Entry(1).Actor
	r.EndRidingBattle()
	r.Mount = nil
	q.Roster[0][5].reset()
	p.Skills[0] = 40330
	p.Loyalty = 100
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Owner: 1, Pet: p}); code != 0 {
		t.Fatal(code)
	}
	q.data.Skills.Skills = append(q.data.Skills.Skills, resource.Skill{Fields: [18]int32{260}})
	q.data.Skills.Techs[1].Skill = 1
	q.data.Skills.Techs[1].Fields[2] = 260
	riderCmd := resource.Command{Action: 2507, Tech: 100, Target: 0}
	r.Commands[0] = riderCmd
	pet := q.Entry(3)
	pet.Actor.Commands[0] = resource.Command{Action: 2507, Tech: 101, Target: 0}
	pet.Actor.State = 3
	q.selection = func() uint32 { return 0xffffffff }
	var phases []string
	q.notices.Mounted = func(owner int, grade, steps int32) bool {
		phases = append(phases, "mount")
		return owner == 1 && steps == 100
	}
	q.notices.Dismount = func(owner int) bool { phases = append(phases, "dismount"); return owner == 1 }
	rules := ReadBattleRules(nil)
	if err := q.ExecuteTurn(123, q.data, rules); err != nil {
		t.Fatal(err)
	}
	if r.Mount == nil || q.Entry(3) != nil || !strings.Contains(string(q.Transcript), "RID|1|a0|d5|f80000|") || p.Fields[10] != l.State.ForcePoint {
		t.Fatal(string(q.Transcript), l.State.ForcePoint, p.Fields[10])
	}
	q.AdvanceRound()
	r.Mount.State = 3
	r.Mount.Commands[0] = resource.Command{Action: 2508, Tech: 100, Target: 10}
	q.Entry(2).Fields[60] = 1
	if err := q.ExecuteTurn(124, q.data, rules); err != nil {
		t.Fatal(err)
	}
	if r.Mount != nil || q.Entry(3) == nil || strings.Join(phases, ",") != "mount,dismount" || !strings.Contains(string(q.Transcript), "A|f2001|d") {
		t.Fatal(phases, string(q.Transcript))
	}
}

func TestBattleRiderBreakDeathOrder(t *testing.T) {
	for _, damage := range []int32{20, 60, 300} {
		q, l, p := riderBreakFixture(t, 261)
		calls := 0
		q.notices.Dismount = func(owner int) bool {
			calls++
			return owner == 1 && p.Fields[9] == max(0, 60-damage) && l.State.HP == 100 && p.Flags&1 == 0 && l.State.DeadPetCount == 0
		}
		if !q.finishRiderBreak(0, 160, ridingReflections{damage, []int{10}}) {
			t.Fatal(damage, string(q.Output))
		}
		pet := q.AtPosition(5)
		if calls != 1 || pet == nil || pet.Actor.Pet != p || q.Entry(1).Actor.Mount != nil || p.Status.Values[0] != 80 || !strings.Contains(string(q.Output), "p\\zet|11|F|") || !strings.HasSuffix(string(q.Output), "FF|") {
			t.Fatal(damage, string(q.Output))
		}
		if (damage >= 60) != (p.Flags&1 != 0) || (damage >= 60) != (l.State.DeadPetCount == 1) || (damage == 300) != (pet.Actor.State == 6) || (damage == 300) != (l.State.DefaultPet == -1) {
			t.Fatal(damage, p.Flags, l.State.DeadPetCount, pet.Actor.State, l.State.DefaultPet)
		}
	}
}

func TestBattleRiderBreakCommand(t *testing.T) {
	for _, skill := range []int32{261, 263} {
		q, _, p := riderBreakFixture(t, skill)
		q.Entry(2).Fields[60] = 1
		if err := q.dispatchCommand(0, ReadBattleRules(nil), time.Unix(123, 0)); err != nil {
			t.Fatal(err)
		}
		if !strings.HasPrefix(string(q.Output), "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f2001|d") || q.Entry(2).Actor.Enemy.HP != 500 || q.Entry(2).Fields[60] != 0 || p.Fields[9] >= 60 || q.Entry(3) == nil {
			t.Fatal(skill, string(q.Output), p.Fields[9])
		}
	}
}
