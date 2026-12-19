package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
)

type petParticipation struct {
	pet              *character.Pet
	commands, credit int32
}

type battleRewards struct {
	scored                 bool
	participants, eligible int
	levels                 int32
	owners                 [5]ownerReward
}

type ownerReward struct {
	items                             [3]rewardItem
	delivered, finishFame, rewardFame bool
	login                             *character.Login
	eligible                          bool
	player                            rewardProgress
	pets                              [5]rewardProgress
}

type rewardProgress struct {
	pet              *character.Pet
	amount, credited int32
	levels           int
	applied, done    bool
	processed        bool
}

func rewardEligible(round, passes, hp int32, flags uint32) bool {
	limits := [30]int32{0, 1, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 18, 18, 19, 19}
	return hp > 0 && flags&1 == 0 && (round == 1 || round >= 30 || round >= 0 && passes <= limits[round])
}

func rewardAmount(base int32, solo, fever bool, enemy, level, rate int32) int32 {
	if fever {
		base *= 2
	}
	if solo {
		base = damageInt(float64(base) * 1.2)
	}
	value := float32(base)
	distance := enemy - level
	if distance >= 6 {
		distance += 5
	} else {
		distance = level - enemy
	}
	if distance > 0 {
		penalty := float32(value/30) * float32(distance)
		value -= float32(penalty)
	}
	return max(1, speedInt(value)*rate)
}

func (b *BattleRuntime) prepareRewards(cfg config.Primary) bool {
	if b.rewards != nil {
		return true
	}
	if b.Round < 0 {
		return false
	}
	rewards := &battleRewards{}
	if b.Type == 2 || b.AccountingMode == 1 {
		b.rewards = rewards
		return true
	}
	rates, ok := cfg.PartyExperienceRates()
	if !ok {
		return false
	}
	multiplier := max(1, cfg.Integer("baseexprate", 1))
	discard := func(value int32) { b.ExperienceTotal -= max(0, value) }
	for i := range rewards.owners {
		e := &b.Roster[0][i]
		a := &e.Actor
		l := a.Player
		if l == nil || l.State.WhichType != 1 {
			continue
		}
		s := &l.State
		r := &rewards.owners[i]
		r.login = l
		r.eligible = rewardEligible(b.Round, a.PassCount, s.HP, s.DataFlags1)
		if r.eligible {
			rewards.eligible++
		} else {
			discard(a.ExperienceCredit)
			a.ExperienceCredit = 0
		}
		active := b.selectedPet(e)
		selected := -1
		for slot := range r.pets {
			pet := l.Pets[slot]
			if pet == nil {
				continue
			}
			mode := pet.Fields[70] & 15
			rp := &r.pets[slot]
			rp.pet = pet
			if mode == 0 {
				continue
			}
			passes := a.ReservePass[slot]
			var commands int32
			if active != nil && active.Pet == pet {
				passes, commands, rp.amount = active.PassCount, active.CommandCount, active.ExperienceCredit
				active.ExperienceCredit = 0
			} else if saved := a.reserveRewards[slot]; saved.pet == pet {
				commands, rp.amount = saved.commands, saved.credit
			}
			if rewardEligible(b.Round, passes, pet.Fields[9], pet.Flags) && (commands > 1 || commands == 1 && mode == 2) {
				if selected >= 0 {
					discard(r.pets[selected].amount)
					r.pets[selected].amount = 0
				}
				selected = slot
			} else {
				discard(rp.amount)
				rp.amount = 0
			}
		}
		e.Fields[10] = int32(selected)
		if !r.eligible && selected < 0 {
			continue
		}
		rewards.participants++
		if s.HP > 0 && s.DataFlags1&1 == 0 {
			level := s.Level
			if selected >= 0 {
				pl := r.pets[selected].pet.Fields[8]
				if !r.eligible || pl >= level {
					level = pl
				}
			}
			rewards.levels += level
		}
	}
	share := max(0, b.ExperienceTotal) / int32(max(1, rewards.participants))
	rate := float32(float64(rates[max(0, rewards.eligible-1)]) * .01)
	base := speedInt(rate * float32(share))
	for i := range rewards.owners {
		r := &rewards.owners[i]
		if r.login == nil || r.login.State.DataFlags1&1 != 0 {
			continue
		}
		e := &b.Roster[0][i]
		a := &e.Actor
		selected := e.Fields[10]
		solo := selected < 0 || !r.eligible
		amount := func(level int32) int32 {
			fever := b.notices.SkillFever != nil && b.notices.SkillFever(a.Number, b.Now)
			return rewardAmount(base, solo, fever, b.Counters[1], level, multiplier)
		}
		if r.eligible {
			r.player.amount = amount(r.login.State.Level)
			a.ExperienceCredit = r.player.amount
		}
		if selected >= 0 {
			rp := &r.pets[selected]
			rp.amount = amount(rp.pet.Fields[8])
		}
	}
	b.rewards = rewards
	return true
}
