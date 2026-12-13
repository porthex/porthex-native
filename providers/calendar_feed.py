from pathlib import Path
from datetime import datetime, timezone
import os, tempfile
ROOT=Path(os.environ['LOCALAPPDATA'])/'Porthex'/'Corpo'
OUT=ROOT/'calendar.inc'
TOKEN=ROOT/'google_widget_token.json'
def clean(value, limit=72):
    text = " ".join(str(value or "").replace("#", " ").replace("=", " ").replace("\r", " ").replace("\n", " ").split())
    return text[:limit] or "-"


def event_start(event):
    value = event.get("start", {})
    value = value.get("dateTime") or value.get("date") or ""
    if not value:
        return "NEXT 7 DAYS"
    try:
        return datetime.fromisoformat(str(value).replace("Z", "+00:00")).astimezone().strftime("%a %H:%M")
    except Exception:
        return clean(value, 32)


values={'CalendarStatus':'GOOGLE LOGIN REQUIRED','CalendarDetail':'Complete the Google browser authorization.'}
try:
    if not TOKEN.exists():
        raise RuntimeError("Google authorization is not complete")
    from google.auth.transport.requests import Request
    from google.oauth2.credentials import Credentials
    from googleapiclient.discovery import build

    creds = Credentials.from_authorized_user_file(str(TOKEN))
    if creds.expired and creds.refresh_token:
        creds.refresh(Request())
        temp = TOKEN.with_suffix('.tmp')
        temp.write_text(creds.to_json(), encoding='utf-8')
        os.replace(temp, TOKEN)
    if not creds.valid:
        raise RuntimeError("Google authorization expired")

    calendar = build("calendar", "v3", credentials=creds, cache_discovery=False)
    events = calendar.events().list(
        calendarId="primary",
        timeMin=datetime.now(timezone.utc).isoformat(),
        maxResults=10,
        singleEvents=True,
        orderBy="startTime",
    ).execute().get("items", [])
    if events:
        values["CalendarStatus"] = clean(events[0].get("summary") or "UNTITLED EVENT", 46)
        values["CalendarDetail"] = clean(event_start(events[0]), 40)
    else:
        values["CalendarStatus"] = "NO UPCOMING EVENTS"
        values["CalendarDetail"] = "Google Calendar connected / next 7 days"
except Exception:
    if TOKEN.exists():values['CalendarDetail']='Check calendar access and try again.'
values["GoogleDataUpdated"] = datetime.now().strftime("%Y-%m-%d %H:%M")
text = "".join(f"{key}={value}\n" for key, value in values.items())
fd, tmp = tempfile.mkstemp(prefix="GoogleData-", suffix=".inc", dir=ROOT)
os.close(fd)
Path(tmp).write_text(text, encoding="utf-8")
os.replace(tmp, OUT)
