package app

import (
	"fmt"
	"strconv"
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

type battleChoice struct {
	ref    partyCandidate
	battle battleHandle
	label  string
}

func (s *server) watchAllowed(v *player) bool {
	cfg := s.cfg.primary
	if cfg.Integer("battlewatchfloormode", 0) <= 0 {
		return true
	}
	a := &v.login.State
	if a.MapID != 0 {
		return false
	}
	list := cfg.Text("battlewatchfloor", "1401,33221,43131,59553,59972,59973,59974,59975,59976,59977,59978,59979,59980,59981", 4096)
	for count := 0; list != "" && count < 512; {
		var value string
		value, list, _ = strings.Cut(list, ",")
		var id int64
		fmt.Sscanf(value, "%d", &id)
		if id < 0 || id > 2147483647 {
			continue
		}
		count++
		if int32(id) == a.Floor {
			return true
		}
	}
	return false
}

func (s *server) battleCandidates(p *link, v *player, duel bool) ([]battleChoice, bool) {
	if duel && v.walk.follower {
		return nil, false
	}
	var choices []battleChoice
	found := false
	for _, h := range s.world.Objects.At(frontCell(p, v)) {
		for _, slot := range s.slots {
			q := s.links[slot]
			u := s.observer(q)
			if u == nil || u.presence.Object != h {
				continue
			}
			found = true
			a := &u.login.State
			label := a.Name
			if duel {
				if u.walk.battle || a.OtherFlags&64 != 0 || a.DataFlags1&16 == 0 || u.walk.follower {
					break
				}
				id := int32(1335)
				if u.walk.members != [4]session.ID{} {
					id = 1334
				}
				label += " [" + s.cfg.messages[id] + "]"
			} else if !u.walk.battle {
				break
			}
			choices = append(choices, battleChoice{partyCandidate{q.entry.ID, h}, u.battle, label})
			if len(choices) == 10 || !duel && len(choices) == 7 {
				return choices, true
			}
			break
		}
	}
	return choices, found
}

func (s *server) battleWindow(p *link, v *player, seq int32, choices []battleChoice) string {
	prefix := int32(682)
	if seq == 2 {
		prefix = 1332
	}
	text := s.cfg.messages[prefix]
	v.battleChoices = nil
	for _, choice := range choices {
		if choice.label == "" || len(text)+len(choice.label)+1 > 1024 {
			break
		}
		text += choice.label + "\n"
		v.battleChoices = append(v.battleChoices, choice)
	}
	// Forward cancellation to the handler so the client also leaves selection mode.
	if !p.entry.OpenWindow(-1, seq, -1, 0, 2) {
		return ""
	}
	return strings.TrimSuffix(Numbers("BZ", 2, 2, seq, -1), "\n") + protocol.Escape(text) + " \n"
}

func (s *server) nearbyBattle(p *link, v *player, duel bool, now time.Time) string {
	if !duel && !s.watchAllowed(v) {
		return ""
	}
	seq := int32(5)
	if duel {
		seq = 2
	}
	if p.entry.HasWindow(-1, seq) {
		p.entry.CloseWindow()
	}
	v.battleChoices = nil
	choices, found := s.battleCandidates(p, v, duel)
	switch len(choices) {
	case 0:
		reset := Numbers("dAgg", 0, 0)
		if !found {
			msg := textPacket("Zd", s.cfg.messages[1329])
			if duel {
				return reset + msg
			}
			return msg + reset
		}
		if duel {
			return reset + textPacket("Zd", s.cfg.messages[1331])
		}
		return reset
	case 1:
		return s.startBattleChoice(p, v, choices[0], seq, true, now)
	default:
		return s.battleWindow(p, v, seq, choices)
	}
}

func (s *server) receiveBattleMenu(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	op := protocol.Field(q.fields, 0)
	seq := n(3)
	if op == "xD" && seq != 2 && seq != 5 && seq != 369 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	if op != "ik" || !v.walk.follower {
		s.verifyWalk(p, v, n(1), n(2))
	}
	if op != "xD" {
		return handled, []byte(s.nearbyBattle(p, v, op == "ik", q.now))
	}
	choices := v.battleChoices
	v.battleChoices = nil
	if n(4) != -1 || v.login.State.OtherFlags&64 != 0 {
		return handled, nil
	}
	if n(5) != 2 && !(seq == 2 && v.walk.follower) {
		i, _ := strconv.Atoi(protocol.Unescape(protocol.Field(q.fields, 6)))
		if i > 0 && i <= len(choices) {
			return handled, []byte(s.startBattleChoice(p, v, choices[i-1], seq, false, q.now))
		}
		if seq == 2 {
			return handled, []byte(textPacket("Zd", s.cfg.messages[1337]) + Numbers("dAgg", 0, 0))
		}
	}
	return handled, []byte(Numbers("dAgg", 0, 0))
}
