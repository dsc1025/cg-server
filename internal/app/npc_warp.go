package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"strings"
	"time"
)

func (s *server) npcWarp(p *link, v *player, args [14]int32, now time.Time) bool {
	type traveler struct {
		p    *link
		v    *player
		slot int
	}
	var members []traveler
	anyItem, allItems := false, true
	for _, id := range s.partyIDs(p, v) {
		q := s.links[id.Slot]
		member := s.observer(q)
		if member == nil || q.entry.ID != id || member.walk.battle || member.walk.busy || q.recipient.Scene != p.recipient.Scene {
			return false
		}
		slot := -1
		if args[5] > 0 {
			for i, item := range member.login.Items {
				if item != nil && item.Fields[0] == args[5] {
					slot = i
					break
				}
			}
		}
		anyItem, allItems = anyItem || slot >= 0, allItems && slot >= 0
		members = append(members, traveler{q, member, slot})
	}
	if len(members) == 0 {
		return false
	}
	dest := game.Cell{Map: args[0], Floor: args[1], X: args[2], Y: args[3]}
	allowed := args[5] <= 0 || args[6] == 0 && anyItem || args[6] != 0 && allItems
	if !allowed && args[9] > 0 {
		dest = game.Cell{Map: args[8], Floor: args[9], X: args[10], Y: args[11]}
	}
	if !s.contains(dest) {
		return false
	}
	consume := allowed && args[5] > 0 && args[7] != 0
	for i, m := range members {
		if !allowed && args[9] < 1 {
			dest = cell(m.p)
		}
		if consume {
			if m.slot < 0 {
				continue
			}
			name := m.v.login.Items[m.slot].Text[1]
			if !s.world.EditAssets(m.v.presence, &m.v.login, func(l *character.Login) bool {
				l.Items[m.slot] = nil
				return true
			}) {
				return false
			}
			view := inventoryView{s.cfg, &m.v.login, int32(now.Unix())}
			packet := textPacket("Zd", strings.Replace(s.cfg.messages[1214], "%s", name, 1)) + view.slots(m.v.inventoryPage, m.slot)
			s.sendSelection(m.p, []byte(packet))
			consume = args[6] != 0
		}
		if allowed && args[13] > 0 {
			s.sendSelection(m.p, []byte(Numbers("TFCu", args[13])))
		}
		if !s.transferPlayers(m.p, point(dest), now, false, nil) {
			return false
		}
		if i == 0 {
			dest = cell(m.p)
		}
	}
	return true
}
