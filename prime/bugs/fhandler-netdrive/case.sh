if stat //tsclient > /dev/null 2>&1; then
	if stat //TSCLIENT > /dev/null 2>&1; then echo "ok: //TSCLIENT exists, like //tsclient"
	else echo "BUG: //tsclient exists, but //TSCLIENT doesn't (stat fails), expected both"; fi
fi
