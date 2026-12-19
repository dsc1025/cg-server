package app

import (
	"fmt"
	"time"
)

func (s *server) startBattleChoice(p *link, v *player, choice battleChoice, seq int32, direct bool, now time.Time) string {
	reset := Numbers("dAgg", 0, 0)
	ref := choice.ref
	q := s.links[ref.id.Slot]
	u := s.observer(q)
	valid := u != nil && q.entry.ID == ref.id && u.presence.Object == ref.object && u.battle == choice.battle
	if valid && seq != 369 {
		dx, dy := int64(q.recipient.X)-int64(p.recipient.X), int64(q.recipient.Y)-int64(p.recipient.Y)
		valid = q.recipient.Scene == p.recipient.Scene && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1
	}
	if seq == 2 {
		if valid && !u.walk.battle && u.login.State.DataFlags1&16 != 0 {
			leader, _ := s.partyLeader(ref)
			if leader != nil && leader != p {
				h, code := s.prepareDuel(p, leader, now)
				if code == 0 {
					if s.sendBattleModes(h) {
						s.watchCompanion(v, h, now)
						if policy, ok := s.duelPolicy(); ok && policy.Exempt(int(v.login.State.Floor)) {
							s.refreshRingWatchers()
						}
						return ""
					}
					s.releaseBattle(h)
				}
			}
		}
		if direct {
			return reset + textPacket("Zd", s.cfg.messages[1330])
		}
		return textPacket("Zd", s.cfg.messages[1337]) + reset
	}
	if !valid || !u.walk.battle {
		return reset
	}
	observed := choice.battle
	b, live := s.world.Battle(observed)
	if live {
		entry := b.Entry(u.presence.Actor.Number())
		live = entry != nil && entry.Actor.Session == ref.id && entry.Actor.State != 6
		if live && b.Type == 3 {
			observed = b.Observed
			b, live = s.world.Battle(observed)
		}
	}
	if live {
		h, ok := s.watchBattle(p, observed, now)
		if ok {
			if s.sendBattleModes(h) {
				if s.cfg.setup.Numbers["battledebugmsg"] != 0 {
					msg := textPacket("Zd", fmt.Sprintf(s.cfg.messages[677], v.login.State.Name))
					for side := range b.Roster {
						for i := 0; i < 5; i++ {
							if peer, _ := s.battlePlayer(observed, &b.Roster[side][i]); peer != nil {
								s.sendSelection(peer, []byte(msg))
							}
						}
					}
				}
				return textPacket("LYIm", "P|14|40|0|0")
			}
			s.releaseBattle(h)
		}
	}
	fail := textPacket("Zd", s.cfg.messages[678]) + reset
	if !direct {
		return fail + fail
	}
	return fail
}
