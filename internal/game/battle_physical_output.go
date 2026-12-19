package game

import "fmt"

func (t battleTargets) attackFlags(pos, target int, result strikeResult, hit physicalHit, counter, preserveSleep bool) uint32 {
	flags := t.physicalFlags(pos, result, hit, counter)
	if counter || result.outcome == 3 {
		return flags
	}
	_, victim := t.actorAt(hit.victim)
	f := &t.effectsEntry(target).Fields
	if victim.Commands[0].Action == 1 && f[66] < 1 && f[67] < 1 {
		return flags | 4
	}
	if !preserveSleep && f[66] > 0 && hit.amount > 0 {
		switch hit.flags {
		case 0x2000, 0x4000, 0x8000, 0x10000000, 0x20000000:
		default:
			f[66] = 0
			flags |= 0x100000
		}
	}
	return flags
}

func (t battleTargets) physicalFlags(pos int, result strikeResult, hit physicalHit, counter bool) uint32 {
	var flags uint32
	_, actor := t.actorAt(pos)
	_, victim := t.actorAt(hit.victim)
	if result.cover >= 0 {
		flags |= 0x200
	}
	if result.outcome == 3 && !counter {
		if skills := t.data.Skills; skills != nil {
			if idx, found := skills.TechIndex[victim.Commands[0].Tech]; found && idx >= 0 && idx < len(skills.Techs) {
				switch skills.Techs[idx].Fields[2] {
				case 9:
					return flags | 0x100
				case 0x73:
					return flags | 0x8000008
				}
			}
		}
		return flags | 8
	}
	if actor.Player != nil {
		a, _ := t.damageView(pos, t.data.Enemies)
		d, _ := t.damageView(result.target, t.data.Enemies)
		bonus := strikeTribeRate(a, d, actor.Player, t.data) - tribeRate(a.tribe, d.effectiveTribe)
		if bonus > 0 {
			flags |= 0x40000000
		} else if bonus < 0 {
			flags |= 0x80000000
		}
	}
	if counter {
		flags |= 0x10
	}
	if result.outcome == 3 {
		return flags | 8
	}
	if result.outcome == 1 {
		flags |= 2
	} else {
		flags |= 1
	}
	switch hit.flags {
	case 0x4000, 0x2000, 0x8000, 0x10000000, 0x20000000:
		flags |= uint32(hit.flags)
	case 0x400:
		if !counter {
			flags |= 0x400
		}
	case -2:
		if !counter {
			flags |= 0x2000
		}
	}
	if counter {
		if actor.Commands[0].Action == 42 {
			flags |= 0x1000
		}
		return flags
	}
	return flags
}

func (t battleTargets) physicalDeath(e *BattleEntry, a *BattleActor, severity int) bool {
	if severity != 0 {
		a.ActionFlags |= 1
		a.State = 6
	}
	a.TypeState = 0
	if !t.ClearSubstitute(a) {
		return false
	}
	switch {
	case a.Player != nil:
		a.Player.State.DataFlags1 |= 1
	case a.Pet != nil:
		a.Pet.Flags |= 1
		if severity != 0 {
			a.Pet.Fields[70] = 0
			if owner := t.Entry(a.Owner); owner != nil && owner.Actor.Player != nil {
				previous := owner.Actor.Player.State.DefaultPet
				owner.Actor.Player.State.DefaultPet = -1
				if notify := t.notices.PetChanged; notify != nil && uint32(previous) < 5 {
					notify(a.Owner, int(previous), 0x1000000)
				}
			}
		}
	default:
		a.Flags |= 1
		return t.enemyTalk(e, 25, t.data)
	}
	return true
}

func (b *BattleRuntime) writePhysical(pos, target, format int, flags uint32, damage int32) bool {
	switch format {
	case 0:
		return b.Output.Append(fmt.Sprintf("a%X|d%X|%X|%X|", pos, target, flags, uint32(damage)))
	case 1, 3, 6:
		return b.Output.Append(fmt.Sprintf("d%X|%X|%X|", target, flags, uint32(damage)))
	case 2, 5:
		return b.Output.Append(fmt.Sprintf("a%X|d%X|f%X|%X|", pos, target, flags, uint32(damage)))
	}
	return false
}
