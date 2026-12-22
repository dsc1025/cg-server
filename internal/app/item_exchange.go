package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"strconv"
	"strings"
	"time"
)

func itemNumber(text string) int32 {
	text = strings.TrimLeft(text, " \t\r\n\v\f")
	end := 0
	if len(text) > 0 && (text[0] == '+' || text[0] == '-') {
		end++
	}
	for end < len(text) && text[end] >= '0' && text[end] <= '9' {
		end++
	}
	n, _ := strconv.ParseInt(text[:end], 10, 64)
	return int32(n)
}

func exchangeChoices(text string) ([][2]int32, int32, bool) {
	var choices [][2]int32
	var total int32
	for _, part := range strings.Split(text, ",") {
		key, value, ok := strings.Cut(part, ":")
		weight := itemNumber(key)
		if weight <= 0 || len(choices) == 64 {
			return nil, 0, false
		}
		total += weight
		if !ok {
			break
		}
		choices = append(choices, [2]int32{weight, itemNumber(value)})
	}
	return choices, total, len(choices) != 0
}

func exchangeTarget(text string, roll func(int, int) int) (int32, bool) {
	choices, total, ok := exchangeChoices(text)
	if !ok {
		return 0, false
	}
	n := int32(roll(1, int(total)))
	for _, choice := range choices {
		if n <= choice[0] {
			return choice[1], true
		}
		n -= choice[0]
	}
	return 0, false
}

func (s *server) exchangeItem(p *link, v *player, view inventoryView, slot int) (outcome, []byte) {
	if !v.login.Items[slot].ArgumentValid() || s.itemRoll == nil {
		return failed, nil
	}
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		id, ok := exchangeTarget(l.Items[slot].Text[3], s.itemRoll)
		if !ok {
			return "", true
		}
		l.Items[slot] = nil
		out := view.slots(v.inventoryPage, slot)
		reward := character.NewItem(id, view.now, s.cfg.data, s.cfg.primary, s.itemRoll)
		if reward == nil {
			return out, true
		}
		l.Items[slot] = reward
		name := reward.Text[0]
		if reward.Fields[63] != 0 {
			name = reward.Text[1]
		}
		return out + view.slots(v.inventoryPage, slot) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[1049], name)), true
	})
}

func (s *server) useWarpItem(p *link, v *player, view inventoryView, slot int, now time.Time) (outcome, []byte) {
	item := v.login.Items[slot]
	if !item.ArgumentValid() {
		return failed, nil
	}
	parts := strings.SplitN(item.Text[3], "|", 5)
	if len(parts) < 4 {
		return handled, nil
	}
	var c game.Cell
	for i, n := range [...]*int32{&c.Map, &c.Floor, &c.X, &c.Y} {
		*n = itemNumber(parts[i])
	}
	to := point(c)
	if !s.contains(c) || !s.cfg.data.Walkable(to.Location, to.X, to.Y) {
		return handled, nil
	}
	leader := p
	if v.walk.follower {
		id := s.partyIDs(p, v)[0]
		leader = s.links[id.Slot]
		if s.observer(leader) == nil || leader.entry.ID != id {
			return handled, nil
		}
	}
	var reply []byte
	if !s.transferParty(leader, to, now, func() bool {
		var result outcome
		result, reply = s.commitItem(p, v, func(l *character.Login) (string, bool) {
			l.ConsumeItem(slot)
			out := view.slots(v.inventoryPage, slot)
			if l.Items[slot] == nil && item.Fields[16] != 0 {
				if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
					return "", false
				}
				out += periodicStatus(l)
			}
			return out, true
		})
		return result == handled
	}) {
		return handled, nil
	}
	return handled, reply
}
