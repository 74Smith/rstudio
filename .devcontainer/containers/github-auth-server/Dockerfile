FROM python:3.12.3-bookworm

COPY requirements.txt /tmp/requirements.txt

RUN pip3 install -r /tmp/requirements.txt

COPY src/. /app/

ENTRYPOINT [ "python3", "/app/main.py" ]
