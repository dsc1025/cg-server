package game

import (
	"fmt"
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
)

func (w *World) Summon(h Handle[BattleRuntime], g character.PetFactory, pos int, now time.Time) bool {
	b, ok := w.Battle(h)
	if !ok || g.Data == nil || g.Data.Enemies == nil {
		return false
	}
	_, a := b.actorAt(pos)
	defs := g.Data.Enemies
	if a == nil || a.Enemy.Kind != 2 || a.Commands[0].Action != 81 || a.Spawn == nil || a.Spawn.BattleEnemy == nil || a.Spawn.Index < 0 || a.Spawn.Index >= len(defs.Enemies) {
		return false
	}
	techID := a.Commands[0].Tech
	cost, count := int32(-1), int32(1)
	if t := inputTech(g.Data.Skills, techID); t != nil {
		cost = t.Fields[8]
		if _, raw, found := strings.Cut(t.Text[2], "AR:"); found {
			fmt.Sscanf(raw, "%d", &count)
		}
	}
	if !b.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|", uint32(techID), uint32(cost), uint32(b.Animation), pos)) {
		return false
	}
	fields := &defs.Enemies[a.Spawn.Index].Fields
	selected, other := fields[43], fields[44]
	if selected == 0 {
		selected = other
	} else if other != 0 {
		draw, valid := b.draw(0, 1)
		if !valid {
			return false
		}
		if draw != 0 {
			selected = other
		}
	}
	index, found := defs.Last[selected]
	if !found || selected <= 0 {
		return b.Output.Append("FF|")
	}
	flags := uint32(1)
	for i := 0; i < 10 && count > 0; i++ {
		if b.Roster[1][i].Actor.Number >= 0 {
			continue
		}
		count--
		target := i
		if b.AtPosition(10+i) != nil {
			target = (i + 5) % 10
		}
		summoned, generated := w.makeEnemy(b, g, index, 0, 0, now)
		if !generated {
			continue
		}
		slot, code := b.insert(1, i, summoned, target-i)
		if code != 0 {
			w.releaseSpawn(summoned.Spawn)
			continue
		}
		e := &b.Roster[1][slot]
		e.Actor.ActionFlags |= 0x400
		e.Actor.State = 4
		for j, v := range summoned.Elements {
			if v != 0 {
				flags |= 0x1000000 << j
			}
		}
		spawn := summoned.Spawn
		spawn.Experience = 0
		v := summoned.Enemy
		packet := fmt.Sprintf("%X|%s|a%X|%X|%X|%X|%X|%X|%X|", target+10, v.Name, uint32(v.Image), uint32(v.Level), uint32(v.HP), uint32(v.MaxHP), uint32(v.FP), uint32(v.MaxFP), flags)
		if len(packet) >= 256 || !b.Output.Append(packet) {
			w.releaseSpawn(spawn)
			e.reset()
			return false
		}
		for j := 8; j < len(spawn.Items); j++ {
			item := spawn.Items[j]
			if item.pool == nil {
				continue
			}
			if !w.items.Release(item) {
				w.releaseSpawn(spawn)
				e.reset()
				return false
			}
			spawn.Items[j] = Handle[OwnedItem]{}
		}
	}
	return b.Output.Append("FF|")
}
