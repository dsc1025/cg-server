package game

import (
	"fmt"
	"io"
)

func (w *World) CheckSystem(dst io.Writer, goldLimit int32) int {
	errors := 0
	report := func(format string, args ...any) { fmt.Fprintf(dst, format+"\n", args...); errors++ }
	refs := map[int]Handle[Object]{}
	for i, e := range w.players.entries {
		if a := e.value; a != nil {
			n := w.players.base + i
			p := w.bySession[a.Session]
			if p == nil || w.byKey[a.Key] != p || p.Actor != (Handle[Actor]{n, e.generation, w.players}) {
				report("invalid character index: slot=%d kind=1", n)
				continue
			}
			refs[n] = p.Object
			for _, id := range p.Pets {
				pet, ok := w.Pet(id)
				if !ok || pet.Owner != p.Actor {
					report("invalid pet index: slot=%d", id.Number())
					continue
				}
				if !pet.Bank && uint(pet.Slot) < 5 && p.FieldPets[pet.Slot] != (Handle[Object]{}) {
					refs[id.Number()] = p.FieldPets[pet.Slot]
				}
			}
		}
	}
	for i, e := range w.npcs.entries {
		if n := e.value; n != nil && n.Object != (Handle[Object]{}) {
			refs[w.npcs.base+i] = n.Object
		}
	}
	for h, g := range w.ground {
		if g != nil && g.login.Pets[0] != nil {
			for _, id := range g.presence.Pets {
				if p, ok := w.Pet(id); ok && p.Pet == g.login.Pets[0] {
					refs[id.Number()] = h
				}
			}
		}
	}
	fmt.Fprintln(dst, "---- checking all objects...")
	for i, e := range w.Objects.slots.entries {
		o := e.value
		if o == nil {
			continue
		}
		h, _ := w.Objects.ByNumber(i)
		n := int(o.Fields[1])
		reason := ""
		switch o.Fields[0] {
		case 1:
			if ref, ok := refs[n]; !ok {
				reason = "missing character"
			} else if ref != h {
				reason = "character object mismatch"
			}
		case 2:
			j := n - w.items.base
			if uint(j) >= uint(len(w.items.entries)) || w.items.entries[j].value == nil {
				reason = "missing item"
			} else if w.GroundItem(h) == nil {
				reason = "item object mismatch"
			}
		case 3:
			if n < 1 || n > int(goldLimit) {
				reason = "invalid ground gold"
			}
		}
		if reason != "" {
			report("%s: object=%d value=%d", reason, i, n)
		}
	}
	fmt.Fprintln(dst, "---- checking all characters...")
	for i, e := range w.pets.entries {
		if pet := e.value; pet != nil && (pet.Pet == nil || pet.Pet.Fields[0] != 3) {
			report("invalid pet index: slot=%d", w.pets.base+i)
		}
	}
	for n, h := range refs {
		if o, ok := w.Objects.Get(h); !ok || o.Fields[0] != 1 || int(o.Fields[1]) != n {
			report("invalid character object: character=%d object=%d", n, h.Number())
		}
	}
	for _, e := range w.battles.entries {
		if e.value == nil {
			continue
		}
		for side := range e.value.Roster {
			for i := range e.value.Roster[side] {
				a := &e.value.Roster[side][i].Actor
				if spawn := a.Spawn; spawn != nil {
					if _, ok := w.npcs.Lookup(spawn.Slot); !ok || spawn.Slot.Number() != a.Number || spawn.BattleEnemy == nil {
						report("invalid enemy index: slot=%d enemy=%d", spawn.Slot.Number(), a.Number)
					}
				}
			}
		}
	}
	return errors
}
