package app

import "github.com/dsc1025/cg-server/internal/protocol"

func (s *server) clientFlags(q request) (outcome, []byte) {
	v := s.saves.players[q.entry.ID]
	if v == nil || !q.entry.Owns(v.lock.Key) || v.login.State.WhichType != 1 {
		return failed, nil
	}
	f := protocol.Integer(protocol.Field(q.fields, 1))
	v.login.State.SetClientFlags(uint32(f))
	return handled, []byte(Numbers("SkBD", f))
}
