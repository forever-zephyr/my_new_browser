#!/bin/bash
set -eu
apt-get update -qq
apt-get install -y apache2 apache2-utils libcurl4-openssl-dev
a2enmod ssl dav dav_fs
mkdir -p /var/www/mb/dav
chown www-data /var/www/mb/dav
echo '<title>First page</title><a href="/next">Next</a>' >/var/www/mb/index.html
htpasswd -bc /etc/apache2/mb.passwd ci ci-fixture
openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj /CN=localhost -addext subjectAltName=DNS:localhost \
 -keyout /etc/ssl/private/mb.key -out /usr/local/share/ca-certificates/mb.crt
update-ca-certificates
cat >/etc/apache2/sites-enabled/mb.conf <<'SITE'
Listen 127.0.0.1:18443
<VirtualHost 127.0.0.1:18443>
 ServerName localhost
 SSLEngine On
 SSLCertificateFile /usr/local/share/ca-certificates/mb.crt
 SSLCertificateKeyFile /etc/ssl/private/mb.key
 DocumentRoot /var/www/mb
 <Directory /var/www/mb/dav>
  Dav On
  FileETag INode MTime Size
  SetEnv no-gzip 1
  AuthType Basic
  AuthName "Browser CI"
  AuthUserFile /etc/apache2/mb.passwd
  Require valid-user
 </Directory>
</VirtualHost>
SITE
# Only bind our dedicated TLS loopback port on this disposable runner.
: >/etc/apache2/ports.conf
apache2ctl configtest
systemctl restart apache2 || { journalctl -u apache2 -n 30; exit 1; }
