package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"strings"
)

func (t battleTargets) scaledCredit(a *BattleActor, amount int32) (int32, bool) {
	if party := t.notices.RewardParty; party != nil {
		count, leader := party(a.Number)
		if count > 0 {
			rate, ok := t.data.Progression.Rate(count, leader)
			if !ok {
				return 0, false
			}
			if amount < 2000000 {
				return (rate*amount + 500) / 1000, true
			}
			scaled := float32(amount) / 1000
			return damageInt(float64(scaled*float32(rate)) + .5), true
		}
	}
	return amount, true
}

func (t battleTargets) petRewardBonus(a *BattleActor, amount int32) (int32, bool) {
	if amount <= 0 {
		return amount, true
	}
	l := a.Player
	defs := t.data.Skills
	for _, skill := range l.Skills {
		if skill.ID != 70 {
			continue
		}
		limit := defs.Limit(70, l.State.MainJob)
		level := min(l.State.Level, l.Status.LevelLimit)
		for i := len(skill.Techs) - 1; i >= 0; i-- {
			tech := inputTech(defs, skill.Techs[i])
			if tech == nil || tech.Fields[2] != 70 || tech.Fields[3] > limit || (tech.Fields[3]-1)*10 > level {
				continue
			}
			rate := int32(1)
			if _, raw, found := strings.Cut(tech.Text[2], "AR:"); found {
				fmt.Sscanf(raw, "%d", &rate)
			}
			rate, ok := t.skillOption(a, t.data, tech, "AR:", rate)
			bonus := float32(float64(float32(rate)) * .01 * float64(amount))
			return speedInt(bonus + float32(amount)), ok
		}
		break
	}
	return amount, true
}

func rewardTotal(previous, amount int32) int32 {
	return int32(min(int64(0x79d7747f), int64(previous)+int64(amount)))
}

func (t battleTargets) grantGrowth(slot int, cfg config.Primary) bool {
	r := &t.rewards.owners[slot]
	a := &t.Roster[0][slot].Actor
	l := r.login
	if l == nil || l != a.Player || l.State.DataFlags1&1 != 0 {
		return true
	}
	if t.data == nil || t.data.Skills == nil {
		return false
	}
	maximum := int(max(1, cfg.Integer("maxlevel", 130)))
	progress := &r.player
	if !progress.applied {
		amount, ok := t.scaledCredit(a, progress.amount)
		if !ok {
			return false
		}
		next := l.State
		next.Exp = rewardTotal(next.Exp, amount)
		levels, ok := next.AdvanceLevels(&t.data.Progression, maximum, max(1, cfg.Integer("charuppoint", 4)))
		if !ok {
			return false
		}
		if a.ActionFlags&0x10000 != 0 {
			next.Charm = min(100, next.Charm+1)
			a.ActionFlags &^= 0x10000
		}
		if levels > 0 {
			next.Charm = min(100, next.Charm+2)
		}
		l.State = next
		a.ExperienceCredit = 0
		progress.credited, progress.levels, progress.applied = amount, levels, true
	}
	if !progress.done {
		if progress.levels > 0 {
			if recalc := t.notices.Recalculate; recalc != nil {
				if !recalc(a) {
					return false
				}
			} else if l.Recalculate(t.data, cfg) != nil {
				return false
			}
		}
		progress.done = true
	}
	allocation := int(cfg.Integer("maxallocpoint", 63))
	if allocation < 0 {
		allocation = 63
	}
	for i := range r.pets {
		rp := &r.pets[i]
		p := rp.pet
		if rp.done || p == nil || l.Pets[i] != p {
			continue
		}
		if !rp.applied {
			mode := p.Fields[70] & 15
			if mode == 1 || mode == 2 {
				amount := rp.amount
				if p.Flags&1 != 0 {
					amount = 0
				}
				saved := a.SelectedSuit
				amount, ok := t.petRewardBonus(a, amount)
				if !ok {
					a.SelectedSuit = saved
					return false
				}
				amount, ok = t.scaledCredit(a, amount)
				if !ok {
					a.SelectedSuit = saved
					return false
				}
				next := *p
				next.Fields[41] = rewardTotal(next.Fields[41], amount)
				levels, ok := next.AdvanceLevels(l, t.data, cfg, maximum, allocation, max(1, cfg.Integer("petuppoint", 1)), t.roll)
				if !ok {
					a.SelectedSuit = saved
					return false
				}
				*p = next
				rp.credited, rp.levels, rp.processed = amount, levels, true
			}
			rp.applied = true
		}
		if l.RecalculatePet(i, t.data, cfg) != nil {
			return false
		}
		rp.done = true
	}
	return true
}
