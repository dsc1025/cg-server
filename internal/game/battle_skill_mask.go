package game

import "github.com/dsc1025/cg-server/internal/resource"

func (b *BattleRuntime) ridingAllowed(e *BattleEntry, d *resource.Data) bool {
	if e.Actor.Mount != nil {
		return true
	}
	pet := b.selectedPet(e)
	if pet == nil || pet.Flags&1 != 0 || pet.Pet.Flags&1 != 0 || pet.ActionFlags&1 != 0 || e.Actor.Player.RidingLevel() <= 0 {
		return false
	}
	p := b.Entry(pet.Number)
	if p == nil || p.Fields[66] > 0 || p.Fields[67] > 0 {
		return false
	}
	ride, ok := d.Growth.Rides[pet.Pet.Fields[2]]
	if !ok || ride[0] == -1 {
		return false
	}
	for _, id := range pet.Pet.Skills {
		if id >= 40330 && id <= 40332 {
			return true
		}
	}
	return false
}

func (b *BattleRuntime) JoinSkillMask(number int, d *resource.Data) uint32 {
	e := b.Entry(number)
	if e == nil || e.Actor.Player == nil || d == nil || d.Skills == nil {
		return 0
	}
	l := e.Actor.Player
	weapon := PlayerBattleView(l).Weapon
	shield := false
	for i := 2; i < 4 && i < len(l.Items); i++ {
		if item := l.Items[i]; item != nil && item.Fields[3] == 7 {
			shield = true
		}
	}
	var mask uint32
	for i, skill := range l.Skills {
		idx, ok := d.Skills.SkillIndex[skill.ID]
		if skill.ID < 0 || !ok || idx < 0 || idx >= len(d.Skills.Skills) {
			continue
		}
		f := d.Skills.Skills[idx].Fields
		switch f[2] {
		case 1, 3:
			if !weaponAllowed(weapon, uint32(f[7])) {
				continue
			}
			if skill.ID == 8 && !shield || skill.ID != 8 && d.Skills.Limit(skill.ID, l.State.MainJob) <= 0 {
				continue
			}
		case 4:
			if !b.ridingAllowed(e, d) {
				continue
			}
		default:
			continue
		}
		mask |= 1 << (i & 31)
	}
	return mask
}
