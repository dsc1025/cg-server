package game

import "fmt"

func (t battleTargets) petChanged(owner, slot int, mask int32) {
	if notify := t.notices.PetChanged; notify != nil {
		notify(owner, slot, mask)
	}
}

func (t battleTargets) changePet(pos int) bool {
	entry, a := t.actorAt(pos)
	selection := int(a.Commands[0].Target)
	if a.Pet != nil {
		entry = t.Entry(a.Owner)
		if entry == nil {
			return true
		}
		pos = t.positionOf(a.Owner)
		selection = 255
	}
	owner := &entry.Actor
	l := owner.Player
	if l == nil {
		return true
	}
	previous := int(l.State.DefaultPet)
	recall := selection == 255
	if !recall {
		pet := l.Pets[selection]
		if selection < 0 || selection >= 5 || pet == nil || pet.Flags&1 != 0 || pet.Fields[9] < 1 || pet.Fields[70] != 1 {
			return true
		}
	}
	if previous != -1 || recall {
		pet := l.Pets[previous]
		slot := uint32(previous)
		if a.Pet != nil {
			pet = a.Pet
			slot = 0xffffffff
		}
		if pet == nil {
			return true
		}
		if old := t.selectedPet(entry); old != nil && old != owner.Mount {
			if pe := t.Entry(old.Number); pe != nil {
				if slot := int(previous); uint(slot) < 5 {
					owner.reserveRewards[slot] = petParticipation{old.Pet, old.CommandCount, old.ExperienceCredit}
					owner.ReservePass[slot] = old.PassCount
				}
				pe.reset()
			}
		}
		if !t.Output.Append(fmt.Sprintf("MON|m%X|0|p%X|", pos, slot)) {
			return false
		}
		pet.Fields[70] = pet.Fields[70]&16 | 1
		if recall {
			l.State.DefaultPet = -1
			t.petChanged(owner.Number, previous, 0x3000000)
			return true
		}
		t.petChanged(owner.Number, previous, 0x3000078)
	}
	l.State.DefaultPet = int32(selection)
	if t.notices.PetEnter == nil || !t.notices.PetEnter(owner.Number, pos/10, t.rosterSlot(pos)) {
		return false
	}
	summoned := t.selectedPet(entry)
	if summoned == nil {
		return false
	}
	summoned.State = 3
	summoned.PassCount = owner.ReservePass[selection]
	saved := owner.reserveRewards[selection]
	if saved.pet == summoned.Pet {
		summoned.CommandCount, summoned.ExperienceCredit = saved.commands, saved.credit
	}
	owner.reserveRewards[selection] = petParticipation{}
	pet := summoned.Pet
	f := &pet.Fields
	f[70] = f[70]&16 | 2
	t.petChanged(owner.Number, previous, 0x3000078)
	name := pet.Text[1]
	if name == "" {
		name = pet.Text[0]
	}
	flags := uint32(9)
	for i, n := range pet.Status.Elements {
		if n != 0 {
			flags |= 1 << (24 + i)
		}
	}
	return t.Output.Append(fmt.Sprintf("MON|m%X|1|p%X|%s|%X|%X|%X|%X|%X|%X|%X|", pos, selection, battleNameEscape.Replace(name[:min(len(name), 32)]), uint32(f[1]), uint32(f[8]), max(0, f[9]), uint32(pet.Status.Values[0]), max(0, f[10]), uint32(pet.Status.Values[1]), flags))
}
