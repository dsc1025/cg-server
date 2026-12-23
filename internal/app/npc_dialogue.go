package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
	"time"
)

type npcDialogue struct {
	object   game.Handle[game.Object]
	sequence int32
	script   *eventScript
	products []int
}

func (s *server) talkNPC(p *link, v *player, text string, radius int32, quiet bool, now time.Time) string {
	return s.interactNPC(p, v, text, radius, quiet, false, now)
}

func (s *server) interactNPC(p *link, v *player, text string, radius int32, quiet, turning bool, now time.Time) string {
	c := cell(p)
	dir := v.login.State.Dir & 7
	var out strings.Builder
	for dist := int32(1); dist <= 2 && dist <= radius; dist++ {
		c.X += offsets[dir][0]
		c.Y += offsets[dir][1]
		for _, h := range s.world.Objects.At(c) {
			n := s.world.NPC(h)
			if n == nil {
				if turning && s.world.Objects.Appearance(h).Pet != nil {
					return ""
				}
				continue
			}
			if !n.Enabled {
				if turning {
					return ""
				}
				continue
			}
			kind := n.State.WhichType
			if dist == 2 && (quiet || kind == 45 || kind == 44 || kind == 42 ||
				n.State.Dir&7 != (dir+4)&7 && !(kind == 29 && n.Definition.Fields[17] > 7)) {
				continue
			}
			switch kind {
			case 45:
				out.WriteString(s.houseWindow(p, v, n, now.Unix()))
			case 40:
				run := eventRun{server: s, p: p, v: v, n: n, now: now}
				run.encounter(n.Definition.Argument, 2)
			case 44:
				if m := n.Mine; m != nil && !v.walk.battle {
					label := [3]int32{848, 851, 852}[m.Mode]
					msg := fmt.Sprintf(s.cfg.messages[847], m.Name, s.cfg.messages[label], m.Owner)
					if len(msg) < 256 {
						out.WriteString(npcWindow(p, v, n, 0, 1, 0, 0, msg, 1))
					}
				}
			case 42:
				run := eventRun{server: s, p: p, v: v, n: n, now: now}
				out.WriteString(run.pilot())
			case 29:
				if v.dialogue.script != nil {
					if p.entry.HasWindow(int32(v.dialogue.object.Number()), 326) {
						p.entry.CloseWindow()
					}
					v.dialogue = npcDialogue{}
				}
				if source, err := n.Definition.EventSource(); err == nil {
					run := eventRun{server: s, p: p, v: v, n: n, now: now, chat: text}
					out.WriteString(run.execute(&eventScript{lines: strings.Split(string(source), "\n")}, 0))
				}
			case 25:
				if n.State.BaseImageNumber != 0 {
					out.WriteString(s.shopMenu(p, v, n, 3, 0))
				}
			}
			if turning {
				return out.String()
			}
		}
	}
	return out.String()
}

func npcWindow(p *link, v *player, n *game.NPC, kind, mask, seq, cancel int32, text string, buttons ...int32) string {
	object := int32(n.Object.Number())
	if !p.entry.OpenWindow(object, seq, cancel, buttons...) {
		return ""
	}
	v.dialogue = npcDialogue{object: n.Object, sequence: seq}
	if seq >= 333 && seq <= 335 {
		text = fmt.Sprintf("%d|%s", p.entry.ShopSerial(), text)
	}
	return strings.TrimSuffix(Numbers("BZ", kind, mask, seq, object), "\n") + protocol.Escape(text) + " \n"
}

func (s *server) shopMenu(p *link, v *player, n *game.NPC, field int, parent uint64) string {
	args := shopFields(n)
	msg, ok := s.cfg.data.Messages[args[field]]
	if args[2] < 0 || (field != 8 && (!ok || args[field] < 0)) {
		return ""
	}
	return shopPrompt(p, v, n, msg, args[2], field == 8, parent)
}

func shopPrompt(p *link, v *player, n *game.NPC, msg string, mode int32, refresh bool, parent uint64) string {
	text := fmt.Sprintf("%d|%d|%s|%s|%d", parent, n.State.BaseImageNumber, n.State.Name, msg, mode)
	if refresh {
		text += "|refresh"
	}
	if len(text)+21 >= 1024 {
		return ""
	}
	return npcWindow(p, v, n, 5, 0, 333, 2, text, 0)
}

func (s *server) receiveNPCWindow(q request) (outcome, []byte) {
	num := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	seq, object, button := num(3), num(4), num(5)
	if seq != 333 && seq != 334 && seq != 335 && seq != 326 && seq != 0 && seq != 1 && seq != 5 && seq != 9 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle || v.login.State.OtherFlags&0x40 != 0 {
		return handled, nil
	}
	d := v.dialogue
	if (seq == 1 || seq == 5 || seq == 9) && d.sequence != seq {
		return unmatched, nil
	}
	v.dialogue = npcDialogue{}
	n := s.world.NPC(d.object)
	if n == nil || d.sequence != seq || int32(d.object.Number()) != object || !n.Enabled {
		return handled, nil
	}
	s.verifyWalk(p, v, num(1), num(2))
	c := cell(p)
	dx, dy := c.X-n.State.X, c.Y-n.State.Y
	if q.entry.Closing || c.Map != n.State.MapID || c.Floor != n.State.Floor || dx < -2 || dx > 2 || dy < -2 || dy > 2 {
		return handled, nil
	}
	if seq == 0 && n.State.WhichType == 45 && button == 4 && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 {
		now := q.now.Unix()
		slot := s.world.SignHouse(n, v.presence, &v.login, now, s.cfg.setup.Numbers["housetime"], s.npcChange)
		if slot >= 0 {
			view := inventoryView{s.cfg, &v.login, int32(now)}
			return handled, []byte(view.slots(0, slot) + s.houseWindow(p, v, n, now))
		}
		return handled, nil
	}
	if seq == 326 && n.State.WhichType == 29 && d.script != nil {
		resume := int(button)
		if button == 0 {
			option, ok := eventInt(protocol.Unescape(protocol.Field(q.fields, 6)))
			if !ok || option < 1 || option > 8 || d.script.labels[-int(option)] == "" {
				return handled, nil
			}
			resume = -int(option)
		}
		run := eventRun{server: s, p: p, v: v, n: n, now: q.now}
		return handled, []byte(run.execute(d.script, resume))
	}
	if n.State.WhichType != 25 || n.State.BaseImageNumber == 0 || seq < 333 {
		return handled, nil
	}
	parent := p.entry.ShopSerial()
	if button == 2 && seq != 333 {
		return handled, []byte(s.shopMenu(p, v, n, 3, parent))
	}
	if button != 0 || len(q.fields) != 8 {
		return handled, nil
	}
	reply := protocol.Unescape(q.fields[7])
	if seq == 333 && (reply == "1" || reply == "2") {
		return handled, []byte(s.shopList(p, v, n, reply == "1", int32(q.now.Unix())))
	}
	if seq == 334 || seq == 335 {
		now := int32(q.now.Unix())
		var updates, reason string
		if seq == 335 {
			updates, reason = s.shopBuy(v, n, d.products, reply, now)
		} else {
			updates, reason = s.shopSell(v, n, reply, now)
		}
		if reason != "" {
			if updates != "" {
				reason = "部分成交。" + reason
			}
			return handled, []byte(updates + shopPrompt(p, v, n, reason, shopFields(n)[2], false, parent))
		}
		return handled, []byte(updates + s.shopMenu(p, v, n, 8, parent))
	}
	return handled, nil
}
