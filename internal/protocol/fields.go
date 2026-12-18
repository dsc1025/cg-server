package protocol

import (
	"bytes"
	"strings"
	"unicode/utf8"
)

func Unescape(s string) string {
	var b strings.Builder
	for i := 0; i < len(s); i++ {
		c := s[i]
		if c == '\\' && i+1 < len(s) {
			i++
			switch s[i] {
			case 'S':
				c = ' '
			case 'n':
				c = '\n'
			case 'r':
				c = '\r'
			}
		}
		b.WriteByte(c)
	}
	return b.String()
}

const alphabet = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"

func Number(v int32) string {
	var b [7]byte
	i := len(b)
	n := uint32(v)
	if v < 0 {
		n = -n
	}
	for {
		i--
		b[i] = alphabet[n%62]
		n /= 62
		if n == 0 {
			break
		}
	}
	if v < 0 {
		i--
		b[i] = '-'
	}
	return string(b[i:])
}
func Integer(s string) int32 {
	negative := strings.HasPrefix(s, "-")
	if negative {
		s = s[1:]
	}
	var n uint32
	for i := 0; i < len(s); i++ {
		d := strings.IndexByte(alphabet, s[i])
		if d < 0 {
			return 0
		}
		n = n*62 + uint32(d)
	}
	if negative {
		n = -n
	}
	return int32(n)
}
func Escape(s string) string {
	return strings.NewReplacer("\\", "\\\\", " ", "\\S", "\r", "\\r", "\n", "\\n").Replace(s)
}
func Fields(line string, upstream bool) []string {
	if end := strings.IndexAny(line, "\r\n\x00"); end >= 0 {
		line = line[:end]
	}
	if line == "" {
		return nil
	}
	if !upstream {
		line = strings.ReplaceAll(line, "\x17", " ")
	}
	return strings.Split(line, " ")
}
func Field(fields []string, i int) string {
	if i < 0 || i >= len(fields) {
		return ""
	}
	return fields[i]
}
func Echo(text string) []byte { return []byte("LOh " + Escape(Unescape(text)) + " \n") }
func Timing(s string) int32   { return max(0, Integer(s)) }
func Line(b []byte, upstream bool) ([]byte, int, error) {
	end := bytes.IndexByte(b, '\n')
	if end >= 65535 || end < 0 && len(b) >= 65535 {
		return nil, 0, ErrFrame
	}
	if end < 0 {
		return nil, 0, nil
	}
	line := b[:end+1]
	if !upstream && !utf8.Valid(line) || bytes.IndexByte(line, 0) >= 0 {
		return nil, 0, ErrFrame
	}
	return line, end + 1, nil
}
