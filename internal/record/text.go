package record

import (
	"strings"
	"unicode/utf8"
)

func cstring(s string) string { s, _, _ = strings.Cut(s, "\x00"); return s }
func unescape(s string) string {
	s = cstring(s)
	var b strings.Builder
	for i := 0; i < len(s); i++ {
		if s[i] != '\\' {
			b.WriteByte(s[i])
			continue
		}
		i++
		if i == len(s) {
			break
		}
		if j := strings.IndexByte("nczy", s[i]); j >= 0 {
			b.WriteByte("\n,|\\"[j])
		}
	}
	return b.String()
}
func prefix(s string, limit int) string {
	i := 0
	for i < len(s) && i < limit && s[i] != 0 {
		r, n := utf8.DecodeRuneInString(s[i:])
		if r == utf8.RuneError && n == 1 || i+n > limit {
			break
		}
		i += n
	}
	return s[:i]
}
func ProfileMail(s string) string { return unescape(s) }
func GuildName(s string) string   { return prefix(unescape(prefix(s, 127)), 31) }
func PetName(s string) string     { return prefix(unescape(s), 31) }
func PetMailName(s string) string { return prefix(unescape(s), 31) }
func PetBackup(s string) (string, bool) {
	s = cstring(s)
	if len(s) >= 32 {
		return "", false
	}
	var b strings.Builder
	for i := 0; i < len(s); i++ {
		if j := strings.IndexByte("\n,|\\", s[i]); j >= 0 {
			b.WriteByte('\\')
			b.WriteByte("nczy"[j])
		} else {
			b.WriteByte(s[i])
		}
	}
	return b.String(), true
}
