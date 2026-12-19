package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
)

func (s *server) useIncense(p *link, v *player, view inventoryView, slot int, inverse, cash bool) (outcome, []byte) {
	q, recipient := p, v
	if v.walk.follower {
		id := s.partyIDs(p, v)[0]
		q = s.links[id.Slot]
		recipient = s.observer(q)
		if recipient == nil || q.entry.ID != id || recipient.walk.follower {
			return handled, nil
		}
	}
	area := recipient.area
	var other string
	result, reply := s.commitItem(p, v, func(l *character.Login) (string, bool) {
		if mode := s.cfg.primary.Integer("tohelosopt", 1); !cash && mode != 0 {
			floors := "100,300"
			if s.cfg.primary != nil {
				floors = s.cfg.primary.Text("tohelosmap", floors, 4096)
			}
			matched := false
			for _, part := range strings.Split(floors, ",") {
				if part != "" && itemNumber(part) == l.State.Floor {
					matched = true
					break
				}
			}
			if (mode > 0) != matched {
				return textPacket("Zd", s.cfg.messages[534]), true
			}
		}
		item := l.Items[slot]
		if inverse && item.Fields[45] != 8 || !inverse && item.Fields[45] != 7 {
			return "", true
		}
		name := item.Text[0]
		if item.Fields[63] != 0 {
			name = item.Text[1]
		}
		if s.itemRoll == nil || len(name) >= 32 || len(l.State.Name) >= 32 || len(recipient.login.State.Name) >= 32 {
			return "", false
		}
		var out string
		if q == p {
			out = textPacket("Zd", fmt.Sprintf(s.cfg.messages[532], name))
		} else {
			out = textPacket("Zd", fmt.Sprintf(s.cfg.messages[533], l.State.Name, recipient.login.State.Name, name))
			other = out
		}
		area.Override89C, area.Override8A0 = item.Fields[47], 0
		if inverse {
			area.Override89C, area.Override8A0 = 0, item.Fields[47]
		}
		area.Override8A4 = item.Fields[46] - int32(s.itemRoll(0, 20)) + 10
		if !cash {
			l.ConsumeItem(slot)
			out += view.slots(v.inventoryPage, slot)
		}
		pt := point(cell(q))
		updated := area
		if !updated.Update(s.cfg.data, recipient.login.State.WhichType, pt.Location, pt.X, pt.Y) {
			return "", false
		}
		area.Values = updated.Values
		if area.Values != recipient.area.Values {
			change := Numbers("OaHi", area.Values[:]...)
			if p == q {
				out += change
			} else {
				other += change
			}
		}
		if cash {
			l.ConsumeItem(slot)
			out += view.slots(v.inventoryPage, slot)
		}
		if other != "" {
			preview := q.stream
			if _, err := preview.Encode([]byte(other), s.dict, false); err != nil {
				return "", false
			}
		}
		return out, true
	})
	if result == handled {
		recipient.area = area
		if other != "" {
			s.sendSelection(q, []byte(other))
		}
	}
	return result, reply
}
