import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
_DEFAULT_SITE = os.path.join(os.path.dirname(ROOT), "razum-website")
SITE_DIR = os.environ.get("RAZUM_WEBSITE_DIR", _DEFAULT_SITE if os.path.isdir(_DEFAULT_SITE) else os.path.join(ROOT, "website"))
PUBLIC = os.path.join(SITE_DIR, "public")
LIB_DIR = os.path.join(ROOT, "libraries")
GH = "https://github.com/umbx-dot/Razum/blob/main"
GH_TREE = "https://github.com/umbx-dot/Razum/tree/main"
