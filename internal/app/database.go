package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/storage"
)

func databaseConfig(s config.Setup) (storage.MySQL, error) {
	for _, k := range []string{"dbservname", "dbusername", "dbpassword", "dbdatabasename", "dbcharset"} {
		if _, ok := s.Text[k]; !ok {
			return storage.MySQL{}, fmt.Errorf("missing %s", k)
		}
	}
	return storage.MySQL{Host: s.Text["dbservname"], User: s.Text["dbusername"], Password: s.Text["dbpassword"], Database: s.Text["dbdatabasename"], Charset: s.Text["dbcharset"], Port: s.Numbers["dbport"]}, nil
}
