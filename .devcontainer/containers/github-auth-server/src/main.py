import os
from flask import Flask, request, redirect, Response, session, render_template
import requests

## A simple Python script that hosts a GitHub login page

client_id = os.getenv("GITHUB_AUTH_CLIENT_ID")
client_secret = os.getenv("GITHUB_AUTH_CLIENT_SECRET")
session_secret = os.getenv("SESSION_SECRET")
workbench_url = os.getenv("WORKBENCH_URL")
groups = os.getenv("RSTUDIO_PASSTHROUGH_GROUPS")

if not client_id or not client_secret:
    raise ValueError("Please set GITHUB_CLIENT_ID and GITHUB_CLIENT_SECRET environment variables")

app = Flask(__name__)

app.secret_key = session_secret

@app.route("/login")
def login():
    return render_template("login.html", client_id=client_id)

# Simple login with GitHub page
@app.route("/verify")
def index():
    if session.get('user_info'):
        return Response(
            f"Hello {session['user_info'].get('login')}! You are now logged in.",
            headers={"X-RStudio-Username": session['user_info'].get("login"),
                     "X-RStudio-Groups": groups}
        )
    return redirect("/login")

@app.route("/logout")
def logout():
    session.pop('user_info', None)
    return redirect("/")

# GitHub will redirect here after the user logs in
@app.route("/callback")
def callback():
    code = request.args.get("code")
    if not code:
        return "Missing code"

    # Send a POST request to GitHub to get the access token
    data = {
        "client_id": client_id,
        "client_secret": client_secret,
        "code": code
    }
    response = requests.post(
        "https://github.com/login/oauth/access_token",
        data=data,
        headers={"Accept": "application/json"}
    )

    # Extract the access token
    if response.status_code != 200:
        return "Failed to get access token"
    
    access_token = response.json().get("access_token")
    if not access_token:
        return "Access token was not in the response"
    
    # Get user info 
    response = requests.get(
        "https://api.github.com/user",
        headers={"Authorization": f"token {access_token}"}
    )

    if response.status_code != 200:
        return "Failed to get user info"
    
    session['user_info'] = response.json()
    app.logger.info(f"User info: {session['user_info']}")
    # Redirect back to the main page
    return redirect("/")

if __name__ == "__main__":
    app.run(debug=True, host="0.0.0.0", port=9091)
