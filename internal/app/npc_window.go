package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strconv"
	"strings"
)

func eventNumber(text string) (int32, string, bool) {
	i := 0
	if len(text) > 0 && (text[0] == '+' || text[0] == '-') {
		i++
	}
	for i < len(text) && text[i] >= '0' && text[i] <= '9' {
		i++
	}
	n, ok := eventInt(text[:i])
	if !ok {
		return 0, text, false
	}
	return n, text[i:], true
}

func (r *eventRun) message(text string) (string, string, bool) {
	if strings.HasPrefix(text, "\"") {
		return strings.Cut(text[1:], "\"")
	}
	id, rest, ok := eventNumber(text)
	msg, found := r.cfg.data.Messages[id]
	return msg, rest, ok && found
}

func (r *eventRun) expand(text string, center bool) (string, bool) {
	var b strings.Builder
	align := false
	for text != "" {
		if text[0] != '@' || len(text) == 1 {
			b.WriteByte(text[0])
			text = text[1:]
			continue
		}
		raw := text[1]
		key := raw | 32
		text = text[2:]
		switch key {
		case 'n':
			b.WriteString(r.v.login.State.Name)
		case 'c':
			align = center
		case 'h':
			seconds := r.v.login.State.HouseLimit - int32(r.now.Unix())
			days, hours, minutes := seconds/86400, seconds%86400/3600, seconds%3600/60
			switch {
			case days != 0:
				fmt.Fprintf(&b, r.cfg.messages[1222], days, hours, minutes)
			case hours != 0:
				fmt.Fprintf(&b, r.cfg.messages[1221], hours, minutes)
			case minutes != 0:
				fmt.Fprintf(&b, r.cfg.messages[1220], minutes)
			default:
				fmt.Fprintf(&b, r.cfg.messages[1219], seconds)
			}
		case 'd', 't':
			id, tail, ok := eventNumber(text)
			if !ok {
				continue
			}
			text = tail
			target := int32(0)
			if key == 't' {
				if !strings.HasPrefix(text, ",") {
					continue
				}
				target, text, ok = eventNumber(text[1:])
				if !ok {
					continue
				}
			}
			seconds := r.ships[id].Seconds(r.now.Unix(), target, key == 't')
			days, hours, minutes := seconds/86400, seconds%86400/3600, seconds%3600/60
			switch {
			case days != 0:
				fmt.Fprintf(&b, r.cfg.messages[1226], days, hours, minutes)
			case hours != 0:
				fmt.Fprintf(&b, r.cfg.messages[1225], hours, minutes)
			default:
				fmt.Fprintf(&b, r.cfg.messages[1224], minutes, seconds%60)
			}
		case 'i', 's':
			id, tail, ok := eventNumber(text)
			if !ok {
				continue
			}
			text = tail
			for slot, item := range r.v.login.Items {
				if item == nil {
					continue
				}
				if key == 's' && item.Fields[0] == id {
					if item.Fields[3] == 48 {
						b.WriteString(strconv.Itoa(int(item.Fields[71])))
					}
					break
				}
				if key == 'i' && int32(slot) == id {
					name := item.Text[0]
					if item.Fields[63] != 0 {
						name = item.Text[1]
					}
					b.WriteString(name)
					break
				}
			}
		default:
			b.WriteByte('@')
			b.WriteByte(raw)
		}
	}
	msg := b.String()
	if align {
		lines := strings.Split(msg, "\\n")
		for i, line := range lines {
			if line != "" && len(line) < 46 {
				lines[i] = strings.Repeat(" ", 23-len(line)/2) + line
			}
		}
		msg = strings.Join(lines, "\\n")
	}
	return msg, len(msg) < 1024
}

func (r *eventRun) window(e *eventScript, line string, replay bool) {
	line, group := strings.CutPrefix(line, "ga")
	line, terminal := strings.CutPrefix(line, "end")
	source, tail, ok := r.message(strings.TrimPrefix(line, "window"))
	if !ok {
		return
	}
	e.labels = map[int]string{}
	var mask int32
	if tail != "" {
		if tail[0] != ',' {
			return
		}
		for token := range strings.SplitSeq(tail[1:], ",") {
			if key, valid := eventLabel(token); valid {
				if group || key < 0 && e.labels[key] != "" {
					return
				}
				e.labels[key] = token + ":"
				if key < 0 {
					mask |= 64
				} else {
					mask |= int32(key)
				}
				continue
			}
			bit := map[string]int32{"ok": 1, "cancel": 2, "yes": 4, "no": 8, "prev": 16, "next": 32}[token]
			if bit == 0 {
				return
			}
			mask |= bit
		}
	}
	if terminal {
		mask = 1
	}
	if e.labels[16] == "" && (len(e.history) == 0 || replay && len(e.history) == 1) {
		mask &^= 16
	}
	msg, ok := r.expand(source, true)
	if !ok {
		return
	}
	var kind int32
	var buttons []int32
	if mask&64 != 0 {
		kind = 2
		buttons = append(buttons, 0)
	}
	for _, bit := range []int32{1, 4, 8, 16, 32} {
		if mask&bit != 0 {
			buttons = append(buttons, bit)
		}
	}
	packet := npcWindow(r.p, r.v, r.n, kind, mask&63, 326, 2, msg, buttons...)
	if packet == "" {
		return
	}
	r.out.WriteString(packet)
	if group {
		peerPacket := strings.TrimSuffix(Numbers("BZ", 0, 0, 326, int32(r.n.Object.Number())), "\n") + protocol.Escape(msg) + " \n"
		for _, id := range r.partyIDs(r.p, r.v) {
			p := r.links[id.Slot]
			if v := r.observer(p); v != nil && p != r.p && p.entry.ID == id {
				r.sendSelection(p, []byte(peerPacket))
				p.entry.CloseWindow()
				v.dialogue = npcDialogue{}
			}
		}
	}
	if terminal || mask == 0 {
		r.p.entry.CloseWindow()
		r.v.dialogue = npcDialogue{}
		return
	}
	if !replay {
		if len(e.history) == 32 {
			e.history = e.history[1:]
		}
		cursor := e.eventCursor
		cursor.pc--
		e.history = append(e.history, cursor)
	}
	r.v.dialogue.script = e
}
