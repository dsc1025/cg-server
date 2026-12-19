package game

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

type BattleRewardGrowth struct {
	Experience int32
	Levels     int
	Processed  bool
}

type BattleRewardItem struct {
	Slot  int
	Image int32
	Name  string
}

type BattleReward struct {
	Player      BattleRewardGrowth
	Pets        [5]BattleRewardGrowth
	Items       [3]BattleRewardItem
	Skills      []int32
	SkillLevels uint32
}

func (r *ownerReward) report(e *BattleEntry) BattleReward {
	out := BattleReward{Player: BattleRewardGrowth{r.player.credited, r.player.levels, true}, SkillLevels: uint32(e.Fields[41])}
	for i, p := range r.pets {
		if p.pet != nil && p.pet == r.login.Pets[i] {
			out.Pets[i] = BattleRewardGrowth{p.credited, p.levels, p.processed}
		}
	}
	for i, item := range r.items {
		out.Items[i] = BattleRewardItem{item.slot, item.image, item.name}
	}
	for i := range r.login.Skills {
		amount := e.Fields[11+i]
		out.Skills = append(out.Skills, amount)
		if amount > 0 {
			e.Fields[11+i] = 0
			e.Fields[41] &^= 1 << i
		}
	}
	return out
}

func (b *BattleRuntime) distributeDuel() {
	if uint(b.Winner) > 1 {
		return
	}
	var pool, count int32
	for slot := 0; slot < 5; slot++ {
		loser := &b.Roster[b.Winner^1][slot].Actor
		if loser.Player != nil {
			amount := int32(float64(loser.Player.State.DuelPoint) * .1)
			loser.ExperienceCredit -= amount
			pool += amount
		}
		if b.Roster[b.Winner][slot].Actor.Player != nil {
			count++
		}
	}
	if count == 0 {
		return
	}
	share := max(1, pool/count)
	for slot := 0; slot < 5; slot++ {
		a := &b.Roster[b.Winner][slot].Actor
		if a.Player == nil {
			continue
		}
		a.ExperienceCredit += share
		if b.Round == 1 && a.ExperienceCredit < 2 {
			a.ExperienceCredit = 0
		}
	}
}

func (t battleTargets) settleScore() {
	if t.rewards.scored {
		return
	}
	if t.Type == 2 {
		t.distributeDuel()
	}
	if t.AccountingMode == 1 {
		for side := range t.Roster {
			for slot := 4; slot >= 0; slot-- {
				a := &t.Roster[side][slot].Actor
				if a.Player == nil {
					continue
				}
				t.finishFame(a)
				s := &a.Player.State
				total := max(0, s.DuelPoint+a.ExperienceCredit)
				s.DuelPoint = min(100000000, total)
				if notify := t.notices.DuelUpdated; notify != nil && (t.Round != 1 || a.ExperienceCredit != 0) {
					notify(a.Number, a.ExperienceCredit, total)
				}
			}
		}
	}
	t.rewards.scored = true
}

func (t battleTargets) finishFame(a *BattleActor) {
	if job := a.Player.State.JobAncestry; job == 100 || job == 110 {
		t.skillFame(a, job, 10)
	}
}

func (w *World) SettleBattleRewards(h Handle[BattleRuntime], d *resource.Data, cfg config.Primary) bool {
	b, ok := w.Battle(h)
	if !ok || b.AbortPending || b.executing || b.Phase != 3 || d == nil {
		return false
	}
	if b.Type == 1 && b.Winner == 0 && b.Completion != nil {
		complete := b.Completion
		b.Completion = nil
		complete()
	}
	if !b.prepareRewards(cfg) || !b.distributeLoot() {
		return false
	}
	t := b.targets(d)
	if b.AccountingMode == 1 || b.Type == 2 {
		t.settleScore()
		return true
	}
	for slot := 4; slot >= 0; slot-- {
		e := &b.Roster[0][slot]
		a := &e.Actor
		r := &b.rewards.owners[slot]
		if r.delivered || r.login == nil || r.login != a.Player || a.Player.State.DataFlags1&1 != 0 {
			continue
		}
		p := w.bySession[a.Session]
		if p == nil || p.Actor.Number() != a.Number {
			continue
		}
		if len(r.login.Skills) > 30 {
			return false
		}
		if !r.finishFame {
			t.finishFame(a)
			r.finishFame = true
		}
		if !t.grantGrowth(slot, cfg) || !t.passiveExperience(0, slot) {
			return false
		}
		if !r.rewardFame {
			if e.Fields[3]&4 == 0 {
				t.applyFame(a, 10)
			}
			r.rewardFame = true
		}
		if !w.grantItems(b, slot, p) {
			return false
		}
		report := r.report(e)
		r.delivered = true
		if notify := b.notices.Reward; notify != nil {
			notify(a.Number, report)
		}
	}
	return true
}
