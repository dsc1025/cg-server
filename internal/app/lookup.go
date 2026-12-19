package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
)

type lookupStore interface {
	LookupAccount(context.Context, string, bool) (string, error)
	ChangeAccountID(context.Context, string, string) error
}

func (s *server) lookupTask(db lookupStore, e *session.Entry, allowed bool, cmd string, args []string) string {
	p := s.accountActor(e, allowed)
	if p == nil {
		return ""
	}
	j := orderedJob{key: p.owner}
	switch cmd {
	case "cdkeysearch", "isaosearch":
		byKey := cmd == "cdkeysearch"
		usage, limit := "usage: [isaosearch account-id]", 42
		j.kind = jobISAO_SEARCH
		if byKey {
			usage, limit = "usage: [cdkeysearch cdkey]", 32
			j.kind = jobCDKEY_SEARCH
		}
		if len(args) != 1 || args[0] == "" || len(args[0]) > limit {
			return usage
		}
		key := args[0]
		if byKey {
			j.key.Account = character.AccountID(key)
		}
		var result string
		j.work = func(ctx context.Context) error {
			var err error
			result, err = db.LookupAccount(ctx, key, byKey)
			return err
		}
		return s.accountTask(p, cmd, j, func(err error) string {
			if err != nil {
				return "Account lookup failed or result too large."
			}
			if result == "" {
				return strings.Replace(s.cfg.messages[1415], "%s", key, 1)
			}
			return result
		})
	case "changeisaoid":
		if len(args) != 2 || len(args[0]) < 1 || len(args[0]) > 32 || len(args[1]) < 1 || len(args[1]) > 42 {
			return "usage: [changeisaoid cdkey new-account-id]"
		}
		target, id := args[0], args[1]
		j.kind = jobCHANGE_ISAO_ID
		j.key.Account = character.AccountID(target)
		j.work = func(ctx context.Context) error { return db.ChangeAccountID(ctx, target, id) }
		return s.accountTask(p, cmd, j, func(err error) string {
			if err != nil {
				return "AccountID update failed."
			}
			return "AccountID saved."
		})
	}
	return ""
}
