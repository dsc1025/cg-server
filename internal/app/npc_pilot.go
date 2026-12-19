package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func (r *eventRun) npcMotion(action int32) {
	n := r.n
	if n.State.OtherFlags&64 == 0 {
		r.watchArea(game.Cell{Map: n.State.MapID, Floor: n.State.Floor, X: n.State.X, Y: n.State.Y}, nil, nil, int(action))
	}
	record := fmt.Sprintf("%s|%d|%d|%d|%d", protocol.Number(int32(n.Object.Number())), n.State.X, n.State.Y, action, n.State.Dir)
	source := game.Recipient{Scene: r.p.recipient.Scene, X: n.State.X, Y: n.State.Y}
	r.viewers(source, false, func(q *link, _ *player) {
		if !q.batch.Motion(record) {
			q.entry.Closing = true
		}
	})
}

func (r *eventRun) pilot() string {
	r.n.State.Dir = (r.v.login.State.Dir + 4) & 7
	r.npcMotion(50)
	args := [5]int32{0, 0, 0, -1, -1}
	r.n.Definition.Arguments(args[:])
	type member struct {
		p    *link
		v    *player
		slot int
	}
	var party []member
	exchange, complete, full := false, true, false
	for _, id := range r.partyIDs(r.p, r.v) {
		p := r.links[id.Slot]
		v := r.observer(p)
		if v == nil || p.entry.ID != id {
			return ""
		}
		l := &v.login
		slot := -1
		reward, inBag := false, false
		for i := 0; i < min(len(l.Items), int(l.State.ItemLimit)); i++ {
			item := l.Items[i]
			if item == nil {
				continue
			}
			if item.Fields[0] == args[3] {
				exchange, inBag = true, i >= 9
				if slot < 0 {
					slot = i
				}
			}
			reward = reward || item.Fields[0] == args[4]
		}
		complete = complete && reward
		full = full || !inBag && freeInventory(l, v.inventoryPage) < 0
		party = append(party, member{p, v, slot})
	}
	send := func(p *link, packet string) {
		if p == r.p {
			r.out.WriteString(packet)
		} else {
			r.sendSelection(p, []byte(packet))
		}
	}
	chat := func(msg string) string {
		return chatPacket(int32(r.n.Object.Number()), "P|"+prepared(r.n.State.Name+": "+msg, 255), 0, 0)
	}
	if complete || !exchange || full {
		packet := textPacket("Zd", r.cfg.messages[1215])
		if complete {
			packet = chat(r.cfg.data.Messages[args[2]])
		} else if !exchange {
			packet = chat(strings.Replace(r.cfg.data.Messages[args[0]], "%s", "", 1))
		}
		for _, m := range party {
			send(m.p, packet)
		}
		return r.out.String()
	}
	for _, m := range party {
		if m.slot < 0 {
			continue
		}
		item := m.v.login.Items[m.slot]
		name := item.Text[1]
		if item.Fields[63] == 0 {
			name = item.Text[0]
		}
		if !r.world.EditAssets(m.v.presence, &m.v.login, func(l *character.Login) bool {
			l.Items[m.slot] = nil
			return true
		}) {
			return r.out.String()
		}
		view := inventoryView{r.cfg, &m.v.login, int32(r.now.Unix())}
		send(m.p, textPacket("Zd", strings.Replace(r.cfg.messages[526], "%s", name, 1))+view.slots(m.v.inventoryPage, m.slot))
	}
	for _, m := range party {
		slot := freeInventory(&m.v.login, m.v.inventoryPage)
		item := character.NewItem(args[4], int32(r.now.Unix()), r.cfg.data, r.cfg.primary, r.itemRoll)
		if item == nil {
			continue
		}
		if slot < 0 || !r.world.EditAssets(m.v.presence, &m.v.login, func(l *character.Login) bool {
			l.Items[slot] = item
			return true
		}) {
			send(m.p, chat(r.cfg.messages[507]))
			continue
		}
		view := inventoryView{r.cfg, &m.v.login, int32(r.now.Unix())}
		packet := view.slots(m.v.inventoryPage, slot)
		if args[1] > 0 {
			packet += chat(r.cfg.data.Messages[args[1]])
		}
		name := item.Text[1]
		if item.Fields[63] == 0 {
			name = item.Text[0]
		}
		send(m.p, packet+textPacket("Zd", strings.Replace(r.cfg.messages[525], "%s", name, 1)))
	}
	return r.out.String()
}
