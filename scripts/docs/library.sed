# GitHub panel screenshots occupy a line of their own. Keep all other images.
s|^[[:space:]]*!\[[^]]*\](\(\./\)\{0,1\}images/panels/[^)]*)[[:space:]]*$||
# Trim empty lines left at the start of a page.
/[^[:space:]]/,$!d
