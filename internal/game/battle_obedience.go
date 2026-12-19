package game

import "fmt"

var obedienceWeights = [22][7]int{
	{82, 18, 0, 0, 0, 0, 0},
	{62, 14, 24, 0, 0, 0, 0},
	{44, 10, 18, 28, 0, 0, 0},
	{0, 6, 14, 24, 28, 28, 0},
	{0, 2, 10, 20, 27, 27, 14},
	{0, 0, 6, 16, 26, 26, 26},
	{0, 0, 2, 12, 25, 25, 36},
	{0, 0, 0, 8, 24, 24, 44},
	{0, 0, 0, 4, 23, 23, 50},
	{0, 0, 0, 0, 22, 22, 56},
	{0, 0, 0, 0, 19, 19, 62},
	{0, 0, 0, 0, 16, 16, 68},
	{0, 0, 0, 0, 13, 13, 74},
	{0, 0, 0, 0, 10, 10, 80},
	{0, 0, 0, 0, 7, 7, 86},
	{0, 0, 0, 0, 4, 4, 92},
	{0, 0, 0, 0, 2, 2, 96},
	{0, 0, 0, 0, 0, 0, 100},
	{0, 0, 0, 0, 0, 0, 100},
	{0, 0, 0, 0, 0, 0, 100},
	{0, 0, 0, 0, 0, 0, 100},
	{0, 0, 0, 0, 0, 0, 100},
}

func (t battleTargets) obedienceChoice(pos int, a *BattleActor) (int, bool) {
	loyalty := a.Pet.Loyalty
	if loyalty < 0 || loyalty > 100 || t.selection == nil {
		return -1, false
	}
	group := int(loyalty)/5 + 1
	if loyalty == 0 {
		group = 0
	}
	draw := selectionIndex(t.selection, 99) + 1
	cmd := &a.Commands[0]
	for choice, weight := range obedienceWeights[group] {
		draw -= weight
		if draw > 0 {
			continue
		}
		switch choice {
		case 1:
			cmd.Action = 7
		case 2:
			cmd.Action = 2
		case 3:
			cmd.Action, cmd.Target, cmd.Tech = 0, -1, -1
		case 4:
			cmd.Action, cmd.Tech = 1, 0x1ce8
		case 5:
			cmd.Action = 4
			// Native code consumes this draw, then selects the first positive weight.
			selectionIndex(t.selection, 100)
			if group == 3 || group == 4 {
				cmd.Target = int32(t.positionOf(a.Owner))
			} else if group >= 5 && group <= 16 {
				lo := int32(10 - pos/10*10)
				target, ok := t.draw(lo, lo+9)
				if !ok {
					return -1, false
				}
				cmd.Target = target
			}
			cmd.Tech = 0x1c84
		}
		return choice, true
	}
	return 7, true
}

func (t battleTargets) obedience(pos int, probe bool) (obeyed, left, ok bool) {
	e, a := t.actorAt(pos)
	if a == nil || a.Pet == nil || a == e.Actor.Mount {
		return true, false, true
	}
	choice, ok := t.obedienceChoice(pos, a)
	if !ok || choice == 6 || probe {
		return choice == 6, false, ok
	}
	if !t.Output.Append(fmt.Sprintf("PNO|a%X|", pos)) {
		return false, false, false
	}
	if choice != 0 {
		return false, false, true
	}
	owner := t.Entry(a.Owner)
	if owner == nil || owner.Actor.Player == nil || t.selectedPet(owner) != a || !t.Output.Append(fmt.Sprintf("PLV|a%X|", pos)) {
		return false, false, false
	}
	l := owner.Actor.Player
	slot := int(l.State.DefaultPet)
	if t.notices.PetLeave != nil {
		if !t.notices.PetLeave(a.Owner, slot, a.Number) {
			return false, false, false
		}
	} else {
		delete(l.Pets, slot)
	}
	l.State.Charm = max(0, l.State.Charm-5)
	l.State.DefaultPet = -1
	a.Pet.Fields[70] = 0
	t.petChanged(a.Owner, slot, 0x1000000)
	e.reset()
	return false, true, true
}

func (t battleTargets) combinationReady(index, pos int) bool {
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	cmd := &a.Commands[0]
	group := t.Order[index].Combination
	if v.Ranged(cmd.Action, cmd.Tech) {
		t.Order[index].Combination = -1
		cmd.Action, cmd.Tech = 4, 0
		return true
	}
	for i := index + 1; i < len(t.Order) && t.Order[i].Combination == group; i++ {
		p := t.positionOf(t.Order[i].Number)
		_, other := t.actorAt(p)
		if other == nil || other.State == 0 || other.State == 6 {
			break
		}
		obeyed, _, ok := t.obedience(p, true)
		if !ok {
			return false
		}
		if obeyed {
			obeyed, ok = t.confusion(p, other)
			if !ok {
				return false
			}
		}
		if !obeyed {
			t.Order[i].Combination = -1
			break
		}
		view, _ := other.view(t.data.Enemies)
		c := &other.Commands[0]
		if view.Ranged(c.Action, c.Tech) {
			c.Action, c.Tech = 4, 0
			break
		}
		effects := t.effectsEntry(p)
		if view.HP > 0 && (effects == nil || effects.Fields[66] < 1 && effects.Fields[67] < 1) {
			return true
		}
	}
	cmd.Action = 4
	return true
}
