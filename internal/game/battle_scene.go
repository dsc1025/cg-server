package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

var battleNameEscape = strings.NewReplacer("\n", "\\n", ",", "\\c", "|", "\\z", "\\", "\\y")

func (e *BattleEntry) sceneFlags(a *BattleActor, data, side uint32) uint32 {
	var flags uint32
	elements := a.Elements
	if a.Player != nil {
		flags = 4
		elements = a.Player.Status.Elements
		if a.Player.State.DefaultPet < 0 {
			flags |= 0x400
		}
		if a.Treatment != 0 {
			flags |= 0x10000000
		}
	} else if a.Pet != nil {
		flags = 8
		elements = a.Pet.Status.Elements
	}
	if data&1 != 0 {
		flags |= 2
	} else {
		for i, v := range e.Fields[65:71] {
			if v > 0 || i >= 4 && v != 0 {
				flags |= 0x10 << i
				break
			}
		}
	}
	for i, v := range elements {
		if v != 0 {
			flags |= 0x1000000 << i
		}
		if e.Fields[54+i] > 0 {
			flags |= 0x4000 << (i * 2)
		} else if i < 3 && e.Fields[54+i] < 0 {
			flags |= 0x8000 << (i * 2)
		}
	}
	if e.Fields[44] > 0 {
		flags |= 0x1000
	}
	if (a.State == 1 || a.State == 5) && side&1 == 0 {
		flags |= 1
	}
	if e.Fields[72] > 0 {
		e.Fields[72]--
		flags ^= 0xf000000
		if e.Fields[72] == 0 {
			a.ActionFlags &^= 4
		} else {
			flags ^= 0x800
		}
	}
	return flags
}

func (a *BattleActor) headEffects(d *resource.Data, mode int) [3]int32 {
	var ids [8]int32
	var enabled [8]bool
	for i := range ids {
		if a.Player != nil && i < len(a.Player.Items) && a.Player.Items[i] != nil {
			item := a.Player.Items[i]
			ids[i], enabled[i] = item.Fields[0], item.Enabled
		} else if a.Pet != nil && i < len(a.Pet.Equipment) && a.Pet.Equipment[i] != nil {
			item := a.Pet.Equipment[i]
			ids[i], enabled[i] = item.Fields[0], item.Enabled
		}
	}
	return d.Appearance.Effects(mode, ids, enabled)
}

func (b *BattleRuntime) Scene(d *resource.Data, mode int, watch bool) string {
	if b.Phase == 3 {
		return "C|20"
	}
	if !watch && b.MagicDuration > 0 {
		b.MagicDuration--
		if b.MagicDuration == 0 {
			b.MagicFlags = 0
		}
	}
	var out strings.Builder
	fmt.Fprintf(&out, "C|%X|", b.MagicFlags)
	for i := range b.barriers {
		wall := &b.barriers[i]
		if wall.duration > 0 {
			wall.duration--
			if wall.duration == 0 {
				wall.tech = 0
			}
		}
	}
	for side := range b.Roster {
		for i := 0; i < 10; i++ {
			e := &b.Roster[side][i]
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			v, data := a.view(d.Enemies)
			if a.Pet != nil && a.Pet.Text[1] != "" {
				v.Name = a.Pet.Text[1]
			}
			heads := a.headEffects(d, mode)
			extra := int32(0)
			if a.Mount != nil {
				a = a.Mount
				m, f := a.view(d.Enemies)
				data, extra = f, m.Image
				v.Level = (v.Level + m.Level + 1) / 2
				v.HP, v.MaxHP, v.FP, v.MaxFP = m.HP, m.MaxHP, m.FP, m.MaxFP
			}
			if a.ActionFlags&1 != 0 {
				continue
			}
			flags := e.sceneFlags(a, data, b.SideFlags[side])
			var weapon int32
			if a.Player != nil && (a.TypeState != 0 || a.copyTurns > 0) {
				weapon = character.EquipmentImage(a.Player.State.BaseBaseImageNumber, a.Player.Items)
			}
			fmt.Fprintf(&out, "%X|%s|%X|%X|%X|%X|%X|%X|%X|%X|%X|%X|", side*10+int(e.Fields[0]), battleNameEscape.Replace(v.Name), uint32(v.Image), uint32(weapon), uint32(v.Level), max(v.HP, 0), uint32(v.MaxHP), max(v.FP, 0), uint32(v.MaxFP), flags, uint32(extra), uint32(heads[0]))
			if mode == 2 {
				fmt.Fprintf(&out, "%X|%X|%X|%X|%X|", uint32(heads[1]), d.Appearance.Gear[heads[1]], uint32(heads[0]), uint32(heads[2]), d.Appearance.Gear[heads[2]])
			}
		}
	}
	return out.String()
}
