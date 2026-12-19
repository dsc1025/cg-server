package game

import "github.com/dsc1025/cg-server/internal/resource"

func (b *BattleRuntime) logout(e *BattleEntry, d *resource.Data) {
	a := &e.Actor
	s := &a.Player.State
	if b.Type == 2 {
		if b.SkillFlags&1 != 0 {
			a.ExperienceCredit = 0
		} else {
			b.SkillFlags |= 2
			var recipients []*BattleActor
			for i := 0; i < 10; i++ {
				other := &b.Roster[1-e.Fields[1]][i].Actor
				if other.Player != nil && other.Player.State.DataFlags1&1 == 0 {
					recipients = append(recipients, other)
				}
			}
			if len(recipients) > 0 {
				amount := max(1, int32(float64(s.DuelPoint)*.1))
				a.ExperienceCredit = -2 * amount
				for _, other := range recipients {
					other.ExperienceCredit += max(1, amount/int32(len(recipients)))
				}
			}
		}
		s.DuelPoint += a.ExperienceCredit
	}
	t := b.targets(d)
	if s.DataFlags1&1 == 0 && t.jobCategory(a) == 1 {
		t.changeFame(a, -10)
	}
}

func (b *BattleRuntime) BeginExit(e *BattleEntry, d *resource.Data, logout bool) {
	if e.Exiting {
		return
	}
	e.Exiting = true
	a := &e.Actor
	if logout {
		b.logout(e, d)
	}
	if a.copyTurns != 0 {
		a.Player.SetBattleSubstitute(nil)
		a.copyTurns = 0
	}
	if !b.initialized || b.Type == 3 {
		return
	}
	b.ExperienceTotal -= max(0, a.ExperienceCredit)
	for i, p := range a.reserveRewards {
		b.ExperienceTotal -= max(0, p.credit)
		a.reserveRewards[i].credit = 0
	}
	if pet := b.selectedPet(e); pet != nil {
		b.ExperienceTotal -= max(0, pet.ExperienceCredit)
		pet.ExperienceCredit = 0
	}
	a.EndRidingBattle()
	a.TypeState, a.State = 0, 6
	s := &a.Player.State
	s.DataFlags1 &^= 1
	s.HP = max(1, s.HP)
	for i := 0; i < 5; i++ {
		if p := a.Player.Pets[i]; p != nil && (p.Flags&1 != 0 || p.Fields[9] < 1) {
			p.Flags &^= 1
			p.Fields[9] = 1
		}
	}
}

func (b *BattleRuntime) ExitStatus(e *BattleEntry) bool {
	return b.initialized && b.Type != 3 && b.notices.Recalculate != nil && e.Exiting
}
