package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/resource"
)

func (b *BattleRuntime) playerMask(e *BattleEntry, d *resource.Data, maximum int) uint32 {
	l := e.Actor.Player
	mask := b.JoinSkillMask(e.Actor.Number, d) &^ uint32(e.Fields[70])
	force := e.Fields[43] > 0
	if force {
		e.Fields[43]--
	}
	space := false
	for i := 8; i < min(maximum, len(l.Items), int(l.State.ItemLimit)); i++ {
		if l.Items[i] == nil {
			space = true
			break
		}
	}
	for i, skill := range l.Skills {
		bit := uint32(1) << (i & 31)
		if mask&bit == 0 {
			continue
		}
		if skill.ID == 2002 || skill.ID == 72 && (b.Type == 2 || !space) || skill.ID == 98 && (force || b.SkillFlags&4 != 0) {
			mask &^= bit
		} else if b.MagicFlags&16 != 0 {
			if n, ok := d.Skills.SkillIndex[skill.ID]; ok && n >= 0 && n < len(d.Skills.Skills) && d.Skills.Skills[n].Fields[2] == 3 {
				mask &^= bit
			}
		}
	}
	return mask
}

func (b *BattleRuntime) petMask(a *BattleActor, e *BattleEntry, d *resource.Data) uint32 {
	var mask uint32
	force := e != nil && e.Fields[43] > 0
	if force {
		e.Fields[43]--
	}
	v, _ := a.view(d.Enemies)
	for i, id := range a.Pet.Skills {
		if i >= 10 || (force || b.SkillFlags&4 != 0) && uint32(id)-9800 < 100 {
			continue
		}
		t := inputTech(d.Skills, id)
		if t == nil || t.Fields[2] < 0 {
			continue
		}
		idx, ok := d.Skills.SkillIndex[t.Fields[2]]
		if !ok || idx < 0 || idx >= len(d.Skills.Skills) {
			continue
		}
		kind := d.Skills.Skills[idx].Fields[2]
		if kind != 1 && (kind != 3 || b.MagicFlags&16 != 0) {
			continue
		}
		if strings.EqualFold(t.Text[1], "TECH_GuardBreak") && uint32(v.Weapon)-4 <= 2 {
			continue
		}
		mask |= 1 << i
	}
	if e != nil {
		mask &^= uint32(e.Fields[70])
	}
	return mask
}

func (b *BattleRuntime) CommandRequest(e *BattleEntry, d *resource.Data, maximum int, petMask *uint32) string {
	a := &e.Actor
	l := a.Player
	side := e.Fields[1]
	flags := b.SideFlags[side^1] & 1
	if b.SideFlags[side]&1 != 0 {
		flags = 0x2001e
	}
	if l.State.OtherFlags&0x80 != 0 || l.State.DataFlags1&1 != 0 {
		flags |= 0x2001c
	}
	if e.Fields[48] > 0 {
		flags |= 4
	}
	if e.Fields[66] > 0 || e.Fields[67] > 0 {
		flags |= 0x14
	}
	mount := int32(-1)
	if l.State.DefaultPet < 0 {
		flags |= 8
	} else {
		flags |= 0x10
		*petMask = 0
		if pet := b.selectedPet(e); pet != nil {
			companion := b.Entry(pet.Number)
			if a.Mount == pet {
				mount = l.State.DefaultPet
				flags |= 0x10014
			}
			if pet.Pet.Flags&1 != 0 || pet.ActionFlags&1 != 0 {
				flags |= 0x20008
			}
			if pet.ActionFlags&1 == 0 {
				flags |= 0x30
			}
			if companion != nil {
				if companion.Fields[48] == 1 {
					flags |= 8
				}
				if companion.Fields[48] > 1 || companion.Fields[66] > 0 || companion.Fields[67] > 0 {
					flags |= 0x20008
				}
			}
			*petMask = b.petMask(pet, companion, d)
		}
	}
	switch PlayerBattleView(l).Weapon {
	case 4:
		flags |= 0x100
	case 5:
		flags |= 0x400
	case 6:
		flags |= 0x200
	default:
		flags |= 0x80
	}
	return fmt.Sprintf("P|%X|%X|%X|%X|0|%X", side*10+e.Fields[0], flags, b.playerMask(e, d, maximum), *petMask, uint32(mount))
}
