package app

import (
	"slices"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

type npcEncounter struct {
	mode, required, repeat, failure, minutes, markFloor, notice int32
	consume, mine                                               bool
	destination                                                 game.Cell
	messages, ids                                               []int32
	colors, modes                                               [4]int32
}

func parseNPCEncounter(text string, stand bool) (npcEncounter, bool) {
	var e npcEncounter
	for i, field := range strings.Split(text, "|") {
		if i >= 23 && stand {
			break
		}
		if field == "" && i != 0 && i != 9 {
			continue
		}
		if i == 3 {
			if stand {
				var n [1]int32
				resource.NPC{Argument: field}.ArgumentGroup(0, n[:])
				e.consume = n[0] == -1
			} else if field == "-1" {
				e.consume = true
			} else if field != "0" {
				return e, false
			}
			continue
		}
		parts := strings.Split(field, ",")
		var values []int32
		for _, part := range parts {
			v, ok := eventInt(part)
			if !ok || (i <= 2 || i == 9 || i == 18) && strings.HasPrefix(part, "-") {
				return e, false
			}
			values = append(values, v)
		}
		n := values[0]
		if len(values) != 1 && i != 1 && i != 4 && i != 9 && i != 18 && i != 21 {
			return e, false
		}
		switch i {
		case 0:
			e.mode = n
			if !stand && n != 2 && n != 3 {
				return e, false
			}
		case 1, 18:
			if len(values) != 4 {
				return e, false
			}
			e.destination = game.Cell{Map: n, Floor: values[1], X: values[2], Y: values[3]}
		case 2:
			e.required = n
		case 4:
			if len(values) > 7 {
				return e, false
			}
			for _, id := range values {
				if id != -1 {
					e.messages = append(e.messages, id)
				}
			}
		case 5:
			e.repeat = n
		case 6:
		case 7:
			e.failure = n
		case 8:
			e.minutes = n
		case 9:
			if len(values) > 16 {
				return e, false
			}
			e.ids = values
		case 10, 12, 14, 16:
			e.colors[(i-10)/2] = max(0, n)
		case 11, 13, 15, 17:
			e.modes[(i-11)/2] = max(0, n)
		case 19:
			e.mine = n != 0
			e.consume = e.consume || e.mine
		case 20:
			e.markFloor = n
		case 21:
			if len(values) > 2 {
				return e, false
			}
		case 22:
			e.notice = n
		default:
			return e, false
		}
	}
	return e, len(e.ids) > 0
}

func (r *eventRun) encounter(text string, trigger int32) bool {
	stand := r.n.State.WhichType == 40
	if r.v.walk.battle || r.n.State.BaseImageNumber == 0 || r.itemRoll == nil {
		return false
	}
	if stand && trigger == 2 {
		r.n.State.Dir = (r.v.login.State.Dir + 4) & 7
		r.npcMotion(50)
	}
	e, ok := parseNPCEncounter(text, stand)
	if !ok || e.destination.Floor > 0 && !r.contains(e.destination) {
		return false
	}
	loc := resource.Location{Group: int(r.n.State.MapID), Floor: uint32(r.n.State.Floor)}
	seq := int32(-1)
	if m := r.cfg.data.FindMap(loc); m != nil && m.Sequence > 0 {
		seq = m.Sequence
	}
	ids := r.partyIDs(r.p, r.v)
	message := func(id int32, index int) {
		msg, found := r.cfg.data.Messages[id]
		if !found {
			return
		}
		color := e.colors[index]
		prefix := "P|"
		if color >= 1000 && color <= 1009 {
			prefix += "[MIC]"
			color -= 1000
		}
		packet := []byte(chatPacket(int32(r.n.Object.Number()), prefix+prepared(shortField(r.n.State.Name+": "+msg, 1023), 2047-len(prefix)), color, e.modes[index]))
		for _, id := range ids {
			if p := r.links[id.Slot]; r.observer(p) != nil && p.entry.ID == id {
				r.sendSelection(p, packet)
			}
		}
	}
	if e.mine && r.cfg.primary.Integer("dungeonclrcheck", 1) == 1 && slices.Contains(r.v.login.State.DungeonClears[:], seq) {
		if e.repeat > 0 {
			message(e.repeat, 1)
		}
		return false
	}
	var slots [5]int
	for i, id := range ids {
		p := r.links[id.Slot]
		u := r.observer(p)
		if u == nil || p.entry.ID != id {
			return false
		}
		if e.required <= 0 {
			continue
		}
		slots[i] = slices.IndexFunc(u.login.Items, func(item *character.Item) bool { return item != nil && item.Fields[0] == e.required })
		if slots[i] < 0 {
			if e.failure != 0 {
				message(e.failure, 3)
			}
			return false
		}
	}
	if stand {
		if r.v.walk.follower {
			return false
		}
		if e.mode != trigger && e.mode != 3 {
			if e.repeat > 0 {
				message(e.repeat, 1)
			}
			return false
		}
	}
	choice := r.itemRoll(0, 6)
	if uint(choice) > 6 {
		return false
	}
	if len(e.messages) > 0 {
		if id := e.messages[choice%len(e.messages)]; id > 0 {
			message(id, 0)
		}
	}
	h, code := r.createEncounter(r.links[ids[0].Slot], game.EncounterRequest{Kind: 1, IDs: e.ids, Location: loc, Marker: seq, ScaleToMap: e.mine}, r.now)
	if code != 0 {
		return false
	}
	b, _ := r.world.Battle(h)
	if e.minutes > 0 || e.destination.Floor > 0 || e.mine {
		s, obj, name := r.server, r.n.Object, r.v.login.State.Name
		b.Completion = func() { s.npcVictory(h, obj, name, e, seq) }
	}
	if e.required > 0 && e.consume {
		for i, id := range ids {
			p := r.links[id.Slot]
			u := r.observer(p)
			slot := slots[i]
			if u == nil || p.entry.ID != id || !r.world.EditAssets(u.presence, &u.login, func(l *character.Login) bool {
				if slot >= len(l.Items) || l.Items[slot] == nil || l.Items[slot].Fields[0] != e.required {
					return false
				}
				l.Items[slot] = nil
				return true
			}) {
				return false
			}
			if slot < 8 || (slot-8)/20 == u.inventoryPage {
				view := inventoryView{r.cfg, &u.login, int32(r.now.Unix())}
				r.sendSelection(p, []byte(view.slots(u.inventoryPage, slot)))
			}
		}
	}
	return true
}
