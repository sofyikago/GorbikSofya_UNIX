import json
import os
import signal
import socket
import time

from confluent_kafka import Consumer, KafkaError, KafkaException, Producer
from confluent_kafka.admin import AdminClient, NewTopic

BOOTSTRAP = "broker:9092"
PARTITIONS = int(os.getenv("PARTITIONS", "12"))
me = socket.gethostname()
running = True


def stop(signum, frame):
    global running
    running = False
    print(f"{me}: получен сигнал {signum}, завершаю после текущей задачи")


signal.signal(signal.SIGTERM, stop)
signal.signal(signal.SIGINT, stop)

# Топики создаём сами (идемпотентно): консьюмер librdkafka не создаёт их автоматически,
# а пока топика нет, воркеры не вступают в группу. Тогда они присоединялись бы
# по одному уже после старта контроллера, и нагрузка распределялась бы неравномерно.
admin = AdminClient({"bootstrap.servers": BOOTSTRAP})
for name in ("tasks", "results"):
    try:
        admin.create_topics([NewTopic(name, num_partitions=PARTITIONS, replication_factor=1)])[name].result()
    except KafkaException as e:
        if e.args[0].code() != KafkaError.TOPIC_ALREADY_EXISTS:
            raise

consumer = Consumer({
    "bootstrap.servers": BOOTSTRAP,
    "group.id": "workers",           # все реплики в одной группе: партиции делятся между ними
    "auto.offset.reset": "earliest",
    "enable.auto.commit": False,     # коммитим сами, после выполнения задачи
    "session.timeout.ms": 10000,     # через 10 с без heartbeat воркер считается умершим
})
producer = Producer({"bootstrap.servers": BOOTSTRAP})
consumer.subscribe(["tasks"])

while running:
    msg = consumer.poll(1.0)
    if msg is None:
        continue
    if msg.error():
        # топик может ещё не существовать при старте — это не ошибка
        if msg.error().code() != KafkaError.UNKNOWN_TOPIC_OR_PART:
            print(f"{me}: {msg.error()}")
        continue
    task = json.loads(msg.value())
    time.sleep(1)
    n = task["n"]
    producer.produce("results", json.dumps({
        "run": task["run"], "n": n, "result": n ** 2, "worker": me,  # вычисление — здесь, в воркере
    }))
    producer.flush()
    try:
        consumer.commit(message=msg, asynchronous=False)
    except KafkaException as e:
        # партицию успели отобрать при перебалансировке: задачу выполнит другой
        print(f"{me}: коммит не удался ({e.args[0].str()})")

consumer.close()  # выходим из группы сразу, без ожидания session.timeout
print(f"{me}: остановлен")
