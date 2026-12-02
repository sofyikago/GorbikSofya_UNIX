import json
import os
import time
import uuid

from confluent_kafka import Consumer, KafkaError, KafkaException, Producer
from confluent_kafka.admin import AdminClient, NewTopic

BOOTSTRAP = "broker:9092"
N = int(os.getenv("TASKS", "12"))
# максимум полезных воркеров: одну партицию читает один воркер группы
PARTITIONS = int(os.getenv("PARTITIONS", "12"))
IDLE_TIMEOUT = 60
run_id = uuid.uuid4().hex  # отсекает результаты и задачи от прошлых запусков

# Создаём топики (если воркеры успели создать их автоматически — не страшно)
admin = AdminClient({"bootstrap.servers": BOOTSTRAP})
for name in ("tasks", "results"):
    fut = admin.create_topics([NewTopic(name, num_partitions=PARTITIONS, replication_factor=1)])[name]
    try:
        fut.result()
    except KafkaException as e:
        if e.args[0].code() != KafkaError.TOPIC_ALREADY_EXISTS:
            raise

# Ждём, пока группа воркеров стабилизируется (состав не меняется 3 с):
# иначе первый успевший воркер заберёт все партиции, а остальные будут простаивать
stable_since, last_members = None, -1
deadline = time.time() + 30
while time.time() < deadline:
    members = -1
    try:
        d = admin.describe_consumer_groups(["workers"])["workers"].result()
        if d.state.name == "STABLE":
            members = len(d.members)
    except KafkaException:
        pass
    if members > 0 and members == last_members:
        stable_since = stable_since or time.time()
        if time.time() - stable_since >= 3:
            break
    else:
        stable_since = None
    last_members = members
    time.sleep(1)
print(f"Воркеров в группе: {last_members}")

# Подписываемся на результаты ДО отправки задач
consumer = Consumer({
    "bootstrap.servers": BOOTSTRAP,
    "group.id": f"controller-{run_id}",
    "auto.offset.reset": "earliest",
    "enable.auto.commit": False,
})
consumer.subscribe(["results"])

# Раскладываем задачи по партициям поровну: иначе хэш ключа может
# отправить несколько задач в одну партицию и нагрузка будет неравномерной
producer = Producer({"bootstrap.servers": BOOTSTRAP})
for i in range(1, N + 1):
    producer.produce("tasks", json.dumps({"run": run_id, "n": i}), partition=i % PARTITIONS)
producer.flush()

# Повторная отправка не нужна: воркер коммитит оффсет только после выполнения,
# поэтому задача упавшего воркера будет прочитана другим после перебалансировки.
# Дубликаты результатов (воркер упал между отправкой результата и коммитом)
# отсекаем по множеству done.
done = set()
last = time.time()
while len(done) < N and time.time() - last < IDLE_TIMEOUT:
    msg = consumer.poll(1.0)
    if msg is None or msg.error():
        continue
    res = json.loads(msg.value())
    if res["run"] != run_id:
        continue
    last = time.time()
    if res["n"] not in done:
        done.add(res["n"])
        print(f"{res['n']}^2 = {res['result']}  (выполнил {res['worker']})")

consumer.close()
if len(done) == N:
    print("Все задачи выполнены")
else:
    print(f"Получено {len(done)} из {N}")
    raise SystemExit(1)
