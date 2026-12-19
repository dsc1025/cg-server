package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestInjurySoulBands(t *testing.T) {
	for _, tc := range []struct{ injury, normal, crystal int32 }{
		{0, 0, 0}, {1, 30, 0}, {25, 30, 0}, {26, 55, 30}, {50, 55, 30}, {51, 80, 40}, {75, 80, 40}, {76, 100, 50}, {100, 100, 50},
	} {
		q, l := durabilityFixture(t)
		l.State.Injury = tc.injury
		a := &q.Entry(1).Actor
		for i, limit := range []int32{tc.normal, tc.crystal} {
			l.Items[1] = &character.Item{Enabled: i == 1, Fields: [79]int32{3: 12}}
			for _, draw := range []int32{max(0, limit-1), min(99, limit)} {
				q.roll = func(lo, hi int) int { return int(draw) }
				if protected, ok := q.soulProtected(a); !ok || protected != (draw >= limit) {
					t.Fatal(tc, i, draw, protected)
				}
			}
		}
	}
}

func TestBattleSpecialDeaths(t *testing.T) {
	q, l := durabilityFixture(t)
	q.AccountingMode = 1
	q.SideKind[0] = 0
	l.State.HP, l.State.DuelPoint = 0, 999
	a, d := &q.Entry(1).Actor, &q.Entry(2).Actor
	a.ActionFlags |= 1
	d.Enemy.HP = 0
	d.Spawn = &BattleSpawn{BattleEnemy: &character.BattleEnemy{Accounting: 500}, Talk: -1}
	var updates int
	q.notices.DuelUpdated = func(owner int, change, total int32) {
		updates++
		if owner != 1 || change != -99 || total != 900 {
			t.Fatal(owner, change, total)
		}
	}
	for i := 0; i < 2; i++ {
		if !q.specialDeaths([]int{0}) || updates != 1 || l.State.DeadCount != 1 || l.State.DuelPoint != 900 || d.enemyDeaths != 1 || d.ExperienceCredit != 49 || a.ExperienceCredit != -49 || q.SkillFlags&2 == 0 || l.State.DataFlags1&1 == 0 || d.Flags&1 == 0 {
			t.Fatal(i, updates, l.State.DeadCount, l.State.DuelPoint, d.enemyDeaths, d.ExperienceCredit, a.ExperienceCredit, q.SkillFlags)
		}
	}
}

func TestDeathCredit(t *testing.T) {
	for _, shared := range []bool{false, true} {
		q, l := durabilityFixture(t)
		e := q.Entry(2)
		d := &e.Actor
		d.enemyExp, d.creditTag, d.Enemy.HP = 999, 1, 0
		a := &q.Entry(1).Actor
		if shared {
			second := *l
			if _, code := q.Insert(0, 1, BattleActor{Number: 3, Player: &second}); code != 0 {
				t.Fatal(code)
			}
			if !q.accountDeath(d, []int{0, 1}, true, false) || q.ExperienceTotal != 998 || a.ExperienceCredit != 499 || q.Entry(3).Actor.ExperienceCredit != 499 || d.enemyDeaths != 2 || second.State.KillPetCount != 1 {
				t.Fatal(q.ExperienceTotal, a.ExperienceCredit, d.enemyDeaths)
			}
		} else {
			var flags uint32
			for i := 0; i < 2; i++ {
				if !q.settleDeath(0, physicalHit{victim: 10}, &flags) {
					t.Fatal(i)
				}
			}
			if q.ExperienceTotal != 999 || a.ExperienceCredit != 999 || d.enemyDeaths != 1 || a.ActionFlags&0x10000 == 0 {
				t.Fatal(q.ExperienceTotal, a.ExperienceCredit, d.enemyDeaths, a.ActionFlags)
			}
		}
		if l.State.KillPetCount != 1 {
			t.Fatal(l.State.KillPetCount)
		}
	}
}

func TestDeathRevivalPenaltyOnce(t *testing.T) {
	q, l := durabilityFixture(t)
	a := &q.Entry(1).Actor
	l.State.Level, l.State.Charm = 15, 12
	l.Status.Attributes = [5]int32{1, 1, 1, 1, 1}
	q.Entry(2).Actor.Enemy.Level = 15
	q.notices.Messages = resource.Messages{664: "%s hurt|", 738: "%s lost|", 739: "%s restored|"}
	draws := []int{50, 50, 49, 0, 49, 0}
	q.roll = func(lo, hi int) int {
		if len(draws) == 0 {
			t.Fatal("unexpected draw", lo, hi)
		}
		n := draws[0]
		draws = draws[1:]
		return n
	}
	for i := 0; i < 3; i++ {
		l.State.HP = 0
		var flags uint32
		for j := 0; j < 2; j++ {
			if !q.settleDeath(10, physicalHit{victim: 0}, &flags) {
				t.Fatal(i, j)
			}
		}
		if l.State.DeadCount != int32(i+1) || l.State.Injury != 40 || l.State.Charm != int32(10-2*i) || l.State.Penalty != int32(min(i, 1)) || a.ActionFlags&0x2000 != 0 || (flags&0x200000 != 0) != (i == 0) {
			t.Fatal(i, flags, l.State.Injury, l.State.Charm, l.State.Penalty, a.ActionFlags)
		}
		if !q.reviveOne(&q.Entry(2).Actor, 0, 0, 0, 0) || l.State.HP != 100 || l.State.Penalty != 0 || a.ActionFlags&0x4000 != 0 {
			t.Fatal(i, l.State.HP, l.State.Penalty, a.ActionFlags)
		}
	}
	if len(draws) != 0 {
		t.Fatal(draws)
	}
}

func TestInjuryMountedAndDuel(t *testing.T) {
	q, l := durabilityFixture(t)
	a := &q.Entry(1).Actor
	p := &character.Pet{Fields: [73]int32{0: 3, 8: 5, 9: 30}, Text: [5]string{"pet", "nick"}}
	p.Status.Attributes = [5]int32{1, 1}
	l.Status.Attributes = [5]int32{1, 3}
	l.State.Level = 10
	a.Mount = &BattleActor{Number: 3, Owner: 1, Pet: p}
	q.notices.Messages[664] = "%s hurt|"
	q.Type = 2
	if applied, ok := q.applyInjury(0, 10, false, 10); !ok || applied {
		t.Fatal("duel")
	}
	q.Type = 1
	if applied, ok := q.applyInjury(0, 10, false, 10); !ok || !applied || p.Fields[38] != 45 || l.State.Injury != 60 || string(q.Deferred) != "CHT|14|4|3|60|nick hurt|actor hurt|" {
		t.Fatal(applied, ok, p.Fields[38], l.State.Injury, string(q.Deferred))
	}
}

func TestCriticalInjuryThreshold(t *testing.T) {
	for _, hp := range []int32{25, 26} {
		q, l := durabilityFixture(t)
		l.State.HP = hp
		var flags uint32
		if !q.criticalInjury(10, strikeResult{outcome: 1, target: 0}, physicalHit{victim: 0}, false, &flags) || (flags != 0) != (hp == 25) || (l.State.Injury != 0) != (hp == 25) {
			t.Fatal(hp, flags, l.State.Injury)
		}
	}
}
