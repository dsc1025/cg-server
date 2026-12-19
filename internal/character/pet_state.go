package character

import "slices"

type PetStates struct {
	States          [5]int32
	Battle, Display int
}

func (l *Login) PlanPetStates(states [5]int32, riding int) (PetStates, bool) {
	plan := PetStates{Battle: -1, Display: -1}
	standby := 0
	for slot, raw := range states {
		value := raw & 255
		state := value &^ 16
		pet := l.Pets[slot]
		if state > 3 || pet == nil && value != 0 || pet != nil && (pet.Flags&1 != 0 || pet.Fields[56] != 0 && value != 0) {
			return PetStates{}, false
		}
		switch state {
		case 3:
			plan.States[slot] = 3
			continue
		case 2:
			if plan.Battle != -1 {
				return PetStates{}, false
			}
			plan.Battle = slot
		case 1:
			standby++
		}
		if value&16 != 0 {
			if plan.Display != -1 || !slices.Contains(pet.Skills[:], 25600) {
				return PetStates{}, false
			}
			if riding != -1 {
				value = state
			} else {
				plan.Display = slot
			}
		}
		plan.States[slot] = value
	}
	if standby > 3 || standby == 3 && plan.Battle != -1 || riding != -1 && riding != plan.Battle {
		return PetStates{}, false
	}
	return plan, true
}

func (l *Login) SwapPets(from, to int) bool {
	if from < 0 || from >= 5 || to < 0 || to >= 5 || l.Pets[from] == nil {
		return false
	}
	if l.Pets[from].Fields[56] != 0 || l.Pets[to] != nil && l.Pets[to].Fields[56] != 0 {
		return false
	}
	l.Pets[from], l.Pets[to] = l.Pets[to], l.Pets[from]
	if l.Pets[from] == nil {
		delete(l.Pets, from)
	}
	switch l.State.DefaultPet {
	case int32(from):
		l.State.DefaultPet = int32(to)
	case int32(to):
		l.State.DefaultPet = int32(from)
	}
	return true
}
