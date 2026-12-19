package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
)

func (t battleTargets) passiveCost(pos int, a *BattleActor) bool {
	d := t.data.Skills
	cmd := &a.Commands[0]
	tech := inputTech(d, cmd.Tech)
	if tech == nil {
		return true
	}
	cost, ok := t.skillCost(a)
	if !ok {
		return false
	}
	id := tech.Fields[2]
	i, found := d.SkillIndex[id]
	if id == -1 || !found || d.Skills[i].Fields[2] != 2 {
		return true
	}
	paid, ok := t.paySkill(pos)
	if !ok {
		return false
	}
	if !paid {
		cmd.Action, cmd.Tech, cmd.Target = 0, -1, -1
		return true
	}
	return t.Output.Append(fmt.Sprintf("CFP|a%X|d%X|", pos, uint32(cost)))
}

func (t battleTargets) skillCost(a *BattleActor) (int32, bool) {
	id := a.Commands[0].Tech
	if a.Player != nil && a.SelectedSuit[0] != -1 {
		if a.SuitCost > 0 {
			return a.SuitCost, true
		}
		if a.OriginalTech[0] >= 0 {
			id = a.OriginalTech[0]
		}
	}
	if a.State == 2 && a.Cost >= 0 {
		return a.Cost, true
	}
	tech := inputTech(t.data.Skills, id)
	cost := int32(-1)
	if tech != nil {
		cost = tech.Fields[8]
	}
	if a.Player != nil {
		cost = 0
		if tech != nil {
			cost = a.Player.SkillCost(tech, t.data.Skills)
		}
	} else if a.Pet != nil {
		owner := t.Entry(a.Owner)
		if owner == nil || owner.Actor.Player == nil || t.data.Skills == nil {
			return 0, false
		}
		l := owner.Actor.Player
		if len(l.Status.Suits) > 0 && t.data.Crafting == nil {
			return 0, false
		}
		rate, err := l.PetCostRate(t.data, t.roll)
		if err != nil {
			return 0, false
		}
		cost = character.PetSkillCost(cost, rate)
	}
	if a.State == 2 {
		a.Cost = cost
	}
	return cost, true
}

func (t battleTargets) chargeSkill(pos int) (bool, bool) {
	_, a := t.actorAt(pos)
	if a == nil {
		return false, false
	}
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return false, ok
	}
	return t.paySkill(pos)
}

func (t battleTargets) paySkill(pos int) (bool, bool) {
	e, a := t.actorAt(pos)
	if a == nil {
		return false, false
	}
	if a.Commands[0].Tech == -1 || a.Player == nil && a.Pet == nil {
		return true, true
	}
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return false, ok
	}
	cost, ok = t.skillCost(a)
	if !ok {
		return false, false
	}
	remaining := max(0, v.FP-cost)
	if a.Player != nil {
		a.Player.State.ForcePoint = remaining
		return true, t.gainSkill(e, -1, false)
	} else {
		a.Pet.Fields[10] = remaining
		if e.Actor.Mount == a {
			e.Actor.splitRidingResource(1)
		}
	}
	return true, true
}
