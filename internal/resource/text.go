package resource

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"unicode/utf8"

	"golang.org/x/text/encoding"
	"golang.org/x/text/encoding/simplifiedchinese"
	"golang.org/x/text/encoding/traditionalchinese"
)

type Charset uint8

const (
	Auto Charset = iota
	UTF8
	CP950
	CP936
)
const chunk = 65535

func Decode(data []byte, charset Charset) ([]byte, error) {
	var converter encoding.Encoding
	switch charset {
	case UTF8:
		if utf8.Valid(data) {
			return data, nil
		}
		return nil, errors.New("invalid UTF-8")
	case CP950:
		return decode950(data)
	case CP936:
		converter = simplifiedchinese.GBK
	default:
		return nil, errors.New("unknown character set")
	}
	result, e := converter.NewDecoder().Bytes(data)
	if e != nil || bytes.ContainsRune(result, utf8.RuneError) {
		return nil, errors.New("invalid legacy text")
	}
	return result, nil
}

// Detect probes the same fgets-sized chunks as the legacy resource reader.
func Detect(data []byte) Charset {
	for _, cs := range []Charset{UTF8, CP950} {
		valid := true
		for rest := data; len(rest) > 0; {
			n := min(chunk, len(rest))
			if i := bytes.IndexByte(rest[:n], '\n'); i >= 0 {
				n = i + 1
			}
			line := rest[:n]
			rest = rest[n:]
			if line[0] == '#' {
				continue
			}
			line, _, _ = bytes.Cut(line, []byte{0})
			if _, e := Decode(line, cs); e != nil {
				valid = false
				break
			}
		}
		if valid {
			return cs
		}
	}
	return CP936
}

// glibc CP950 reserves C6A1 through C8FE for private use. Big5-HKSCS assigns other runes there.
func decode950(data []byte) ([]byte, error) {
	var out bytes.Buffer
	decoder := traditionalchinese.Big5.NewDecoder()
	flush := func(part []byte) error {
		if len(part) == 0 {
			return nil
		}
		b, e := decoder.Bytes(part)
		if e != nil || bytes.ContainsRune(b, utf8.RuneError) {
			return errors.New("invalid CP950 text")
		}
		out.Write(b)
		return nil
	}
	start := 0
	for i := 0; i < len(data); i++ {
		lead := data[i]
		if lead < 128 {
			continue
		}
		if i+1 == len(data) || lead < 0xa1 || lead > 0xf9 {
			return nil, errors.New("invalid CP950 lead")
		}
		trail := data[i+1]
		column := int(trail) - 0x40
		if trail >= 0xa1 && trail <= 0xfe {
			column = int(trail) - 0x62
		} else if trail < 0x40 || trail > 0x7e {
			return nil, errors.New("invalid CP950 trail")
		}
		if lead == 0xc6 && trail >= 0xa1 || lead == 0xc7 || lead == 0xc8 {
			if e := flush(data[start:i]); e != nil {
				return nil, e
			}
			out.WriteRune(0xf6b1 + rune((int(lead)-0xc6)*157+column-63))
			start = i + 2
		}
		i++
	}
	if e := flush(data[start:]); e != nil {
		return nil, e
	}
	return out.Bytes(), nil
}

func Field(data []byte, cs Charset, capacity int) (string, error) {
	data, _, _ = bytes.Cut(data, []byte{0})
	decoded, e := Decode(data, cs)
	if e != nil {
		return "", e
	}
	if len(decoded) >= capacity {
		return "", errors.New("converted field exceeds capacity")
	}
	return string(decoded), nil
}
func ReadText(path string, cs Charset) ([]byte, error) {
	b, e := os.ReadFile(path)
	if e != nil {
		return nil, e
	}
	if cs == Auto {
		cs = Detect(b)
		var out bytes.Buffer
		for len(b) > 0 {
			line, rest, found := bytes.Cut(b, []byte{'\n'})
			b = rest
			if len(line) == 0 || line[0] != '#' {
				v, err := Decode(line, cs)
				if err != nil {
					return nil, fmt.Errorf("%s: %w", path, err)
				}
				out.Write(v)
			}
			if found {
				out.WriteByte('\n')
			}
		}
		return out.Bytes(), nil
	}
	v, e := Decode(b, cs)
	if e != nil {
		return nil, fmt.Errorf("%s: %w", path, e)
	}
	return v, nil
}

func YAMLCharset(key string) Charset {
	if key == "petstylefile" {
		return CP936
	}
	return UTF8
}
