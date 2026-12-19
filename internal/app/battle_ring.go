package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) watch() string {
	if c.v.walk.battle {
		return ""
	}
	if c.name == "battlewatch" {
		return c.s.nearbyBattle(c.p, c.v, false, c.q.now)
	}
	c.v.ringWatch = !c.v.ringWatch
	if !c.v.ringWatch {
		return gmChat(c.s.cfg.messages[1820], 0)
	}
	return gmChat(c.s.cfg.messages[1819], 0) + c.s.ringMenu(c.p, c.v)
}

func (s *server) refreshRingWatchers() {
	for _, slot := range s.slots {
		p := s.links[slot]
		if v := s.observer(p); v != nil && v.ringWatch && !v.walk.battle {
			s.sendSelection(p, []byte(s.ringMenu(p, v)))
		}
	}
}

func (s *server) ringMenu(p *link, v *player) string {
	regions := [...][4]int32{{33, 31, 37, 39}, {25, 19, 31, 25}, {37, 19, 43, 25}, {25, 46, 31, 52}, {37, 46, 43, 52}}
	var choices []battleChoice
	var sides [7]int32
	var names [7]string
	found := false
	for i, r := range regions {
		for y := r[1]; y <= r[3]; y++ {
			for x := r[0]; x <= r[2]; x++ {
				for _, obj := range s.world.Objects.At(game.Cell{Floor: 1401, X: x, Y: y}) {
					for _, slot := range s.slots {
						q := s.links[slot]
						u := s.observer(q)
						if u == nil || u.presence.Object != obj {
							continue
						}
						found = true
						b, ok := s.world.Battle(u.battle)
						if !ok || b.Type != 2 {
							break
						}
						e := b.Entry(u.presence.Actor.Number())
						leader, l := s.partyLeader(partyCandidate{q.entry.ID, obj})
						if e == nil || l == nil || l.battle != u.battle {
							break
						}
						j := 0
						for j < len(choices) && choices[j].battle != u.battle {
							j++
						}
						if j == len(choices) {
							if j == 7 {
								break
							}
							choices = append(choices, battleChoice{partyCandidate{leader.entry.ID, l.presence.Object}, u.battle, u.login.State.Name})
							sides[j], names[j] = e.Fields[1], l.login.State.Name
						} else if sides[j] >= 0 && sides[j] != e.Fields[1] {
							choices[j].label = shortField(fmt.Sprintf("%s: %s VS %s", s.cfg.messages[1366+int32(i)], l.login.State.Name, names[j]), 78)
							sides[j] = -1
						}
						break
					}
				}
			}
		}
	}
	if len(choices) > 0 {
		return s.battleWindow(p, v, 369, choices)
	}
	v.battleChoices = nil
	msg := ""
	if !found {
		msg = textPacket("Zd", s.cfg.messages[1329])
	}
	return msg + Numbers("dAgg", 0, 0)
}
