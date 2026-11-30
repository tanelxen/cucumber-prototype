# Скриптинг геймплейной логики

Скрипты движка написаны на AngelScript и работают как компоненты сущностей.
В этом руководстве собраны основные правила и примеры использования API биндингов.

## Подготовка и компиляция

- Скрипты с расширением `.as`, находящиеся в `assets/scripts` и ее подпапках,
  компилируются вместе в один игровой модуль `Game`.
- Чтобы создать заготовку, откройте папку `assets/scripts` в браузере ассетов,
  щелкните правой кнопкой мыши и выберите **Script**. Введите имя класса.
  Заготовка наследуется от `EntityScript` и содержит методы `start()` и
  `update(float dt)`.
- После создания или любого изменения скрипта вручную запустите
  **File → Reload Scripts**. Автоматической компиляции при сохранении нет.
  Если компиляция завершилась ошибкой, проверьте сообщения в Script Console.
- При открытии проекта движок также создает `assets/scripts/as.predefined` с
  описаниями API для автодополнения. Не редактируйте этот файл вручную.
  Для AngelScript рекомендуется VS Code с расширением AngelScript Language
  Server от sashi0034.

После компиляции добавьте скрипт на сущность: в Inspector нажмите
**Add Component → Scripts** и выберите класс. Если класса нет в списке,
перекомпилируйте скрипты и проверьте ошибки компиляции.

## Структура скрипта и жизненный цикл

```java
class PlayerController : EntityScript
{
    void start()
    {
        // Получить компоненты и настроить логику один раз при запуске.
    }

    void update(float dt)
    {
        // Обработка логики каждый кадр. dt — время кадра в секундах.
    }
}
```

`EntityScript` предоставляет:

- `GetOwner()` — сущность-владелец скрипта;
- `GetTransform()` — ее `TransformComponent`;
- `GetScene()` — текущая сцена;
- `start()` — вызывается при запуске сцены;
- `update(float dt)` — вызывается каждый кадр, пока скрипт активен.

Компоненты у сущности могут отсутствовать, поэтому проверяйте полученные
ссылки перед использованием.

### Поля скрипта и Inspector

Публичные поля экземпляра скрипта отображаются в его компоненте в Inspector.
Поддерживаются типы `float`, `int`, `bool`, `string` и ссылки на сущности,
компоненты или другие скрипты. Такие значения сохраняются вместе со сценой и
восстанавливаются при перезагрузке скриптов. Поля `private` не показываются и
не сохраняются как свойства скрипта. Типы вроде `Vector3`, массивов и enum в
Inspector сейчас не поддерживаются.

```java
class WeaponSettings : EntityScript
{
    [Header("Weapon")]
    [Tooltip(Shots remaining in the magazine)]
    [Range(0, 30)]
    int ammo = 30;

    [Header("References")]
    Entity@ instigator;
    TransformComponent@ muzzle;

    [HideInInspector]
    bool initialized = false;
}
```

Для ссылки перетащите сущность из Hierarchy на поле ссылки в Inspector.
Для `Entity@` будет сохранена сама сущность; для `TransformComponent@` или
другого компонентного handle — соответствующий компонент на перетаскиваемой
сущности. Ссылку на скрипт можно назначить, если на целевой сущности уже есть
экземпляр этого класса. Пустую ссылку можно очистить через контекстное меню
поля.

Поддерживаются следующие метаданные AngelScript:

- `[Range(min, max)]` отображает поля `float` и `int` как слайдер с указанными
  границами. Для целочисленного поля используйте целые границы. Это настройка
  виджета Inspector, а не проверка значения, присвоенного из кода.
- `[Header("Название")]` выводит заголовок перед полем.
- `[Tooltip(Текст подсказки)]` показывает подсказку при наведении на поле.
  В текущей реализации текст указывается без кавычек, иначе кавычки также
  попадут в отображаемую подсказку.
- `[HideInInspector]` скрывает поле в Inspector, но само по себе не делает его
  `private`: поддерживаемое поле по-прежнему сохраняется и может использоваться
  скриптом.

Это именно те метаданные, которые обрабатывает текущий Inspector; прочие
метаданные AngelScript не меняют отображение полей.

## Перемещение персонажа

Для управляемого персонажа добавьте на сущность `MovementComponent` через
**Add Component → Movement**. Компонент сам обновляет физическое положение,
ускорение, трение и гравитацию. Скрипт передает ему направление ввода через
`AddMovementInput`; не сдвигайте такого персонажа вручную через Transform.

```java
class PlayerController : EntityScript
{
    private MovementComponent@ movement;
    private TransformComponent@ transform;

    void start()
    {
        @movement = GetOwner().GetMovement();
        @transform = GetTransform();
    }

    void update(float dt)
    {
        if (movement is null || transform is null) return;

        if (Input::GetKey(KeyCode::W))
            movement.AddMovementInput(transform.GetForward(), 1.0f);
        if (Input::GetKey(KeyCode::S))
            movement.AddMovementInput(transform.GetForward(), -1.0f);
        if (Input::GetKey(KeyCode::D))
            movement.AddMovementInput(transform.GetRight(), 1.0f);
        if (Input::GetKey(KeyCode::A))
            movement.AddMovementInput(transform.GetRight(), -1.0f);

        if (Input::GetKeyJustPressed(KeyCode::Space) && movement.IsGrounded())
        {
            movement.Jump();
        }
    }
}
```

`AddMovementInput` накапливает вызовы до шага симуляции и сбрасывает направление
после него. Поэтому можно передавать каждую ось отдельным вызовом, как в примере:
диагональные направления суммируются, а противоположные компенсируются. Если
направление длиннее единицы, оно нормализуется; параметр силы ограничивается
диапазоном `-1..1`. Не умножайте ввод на `dt` — компонент учитывает время сам.

## Ввод и курсор

Клавиши читаются через пространство имен `Input` и перечисление `KeyCode`:

- `Input::GetKey(key)` возвращает `true`, пока клавиша удерживается;
- `Input::GetKeyJustPressed(key)` возвращает `true` один раз в момент нажатия;

Для мыши:
- `Input::GetLeftMouseButtonPressed()` возвращает `true`, пока LMB удерживается;
- `Input::GetLeftMouseButtonJustPressed()` возвращает `true` один раз в момент нажатия LMB;
- `Input::GetRightMouseButtonPressed` возвращает `true`, пока RMB удерживается;
- `Input::GetRightMouseButtonJustPressed()` возвращает `true` один раз в момент нажатия RMB;

Чаще всего стоит использовать JustPressed-версии, чтобы не спамить событиями скрипт. (лучше сформалировать)

```java
class InputExample : EntityScript
{
    void update(float dt)
    {
        if (Input::GetKeyJustPressed(KeyCode::R))
        {
            print("Reload key pressed");
        }

        if (Input::GetLeftMouseButtonJustPressed())
        {
            print("Fire button pressed");
        }
    }
}
```

`GetMouseOffsetX()` и `GetMouseOffsetY()` возвращают изменение положения
курсора с предыдущего обновления ввода. Используйте эти смещения для вращения,
как в примере камеры выше; не умножайте их на `dt`.

`Input::SetCursorEnabled(false)` скрывает курсор, захватывает его для окна и
отключает обработку мыши интерфейсом ImGui. Передайте `true`, чтобы вернуть
обычный курсор и взаимодействие с редактором. Например, можно захватывать мышь
для игрового управления, отпускать по Escape и снова захватывать по клику:

```java
class MouseCapture : EntityScript
{
    private bool cursorCaptured = false;

    void start()
    {
        cursorCaptured = true;
        Input::SetCursorEnabled(false);
    }

    void update(float dt)
    {
        if (Input::GetKeyJustPressed(KeyCode::Escape))
        {
            cursorCaptured = false;
            Input::SetCursorEnabled(true);
        }
        else if (!cursorCaptured && Input::GetLeftMouseButtonJustPressed())
        {
            cursorCaptured = true;
            Input::SetCursorEnabled(false);
        }
    }
}
```

Восстанавливайте курсор, когда открываете меню или выходите из режима управления
мышью. Само отключение скрипта не возвращает курсор автоматически.

В редакторе игровой ввод поступает во время симуляции через игровой viewport.
Если курсор свободен, наведите его на изображение Game View; при захваченном
курсоре ввод остается направленным в игру. Если клавиши или мышь не реагируют,
проверьте, что симуляция запущена и Game View получает ввод.

## Камера на дочерней сущности и поворот мышью

Для простого управления камерой создайте дочернюю сущность персонажа, например
`Head`, и добавьте на нее **Camera** через **Add Component → Camera**.
Разместите `Head` на уровне головы персонажа.

```text
Player (Movement, PlayerController)
└── Head (Camera)
```

Так камера наследует положение и горизонтальный поворот персонажа, но может
иметь собственный вертикальный наклон. В `PlayerController` добавьте публичное
поле `Entity@ head`, а в Inspector назначьте ему дочернюю сущность `Head`.
Transform дочерней сущности можно получить в `start()`:

```java
class PlayerController : EntityScript
{
    Entity@ head;

    private TransformComponent@ transform;
    private TransformComponent@ headTransform;
    float mouseSensitivity = 0.12f;
    float maxPitch = 80.0f;

    void start()
    {
        @transform = GetTransform();

        if (head !is null)
        {
            @headTransform = head.GetTransform();
        }
    }

    void update(float dt)
    {
        if (transform is null) return;

        // Горизонтальное вращение всего персонажа и его дочерней камеры.
        transform.RotateYaw(Input::GetMouseOffsetX() * mouseSensitivity);

        // Вертикально вращаем только Head, ограничивая наклон.
        if (headTransform !is null)
        {
            Vector3 headRotation = headTransform.GetRotation();
            headRotation.x -= Input::GetMouseOffsetY() * mouseSensitivity;
            headRotation.x = Math::max(-maxPitch, Math::min(maxPitch, headRotation.x));
            headTransform.SetRotation(headRotation);
        }
    }
}
```

Это фрагмент для добавления в существующий `PlayerController`: сохраните в нем
получение `MovementComponent` и обработку движения из предыдущего примера.
Вместо `Entity@ head` можно объявить публичное поле
`TransformComponent@ headTransform` и назначить ему Transform сущности `Head`
напрямую в Inspector.

Для управления камерой захватывайте курсор через `Input::SetCursorEnabled(false)`;
освобождайте его при открытии меню. Подробности — в разделе
[«Ввод и курсор»](#ввод-и-курсор).

`GetMouseOffsetX/Y()` возвращают смещение мыши за кадр, поэтому умножайте его
на чувствительность, но не на `dt`. `GetRotation()` и `SetRotation()` используют
углы в градусах. Если вертикальное управление ощущается перевернутым, поменяйте
знак перед смещением Y. Убедитесь, что в игре используется камера на `Head`.

## Анимации и события клипа

Добавьте на сущность `AnimatorComponent` с моделью и клипами. Имена клипов в
вызовах должны совпадать с именами в ресурсе.

```java
class AttackAnimation : EntityScript
{
    private AnimatorComponent@ animator;

    void start()
    {
        @animator = GetOwner().GetAnimator();

        if (animator !is null)
        {
            animator.addNotify("Attack", 0.35f, @OnHitFrame);
            animator.onClipFinished = @OnClipFinished;
            animator.Play("Idle", false, 0.15f);
        }
    }

    void update(float dt)
    {
        if (animator is null) return;

        if (Input::GetKeyJustPressed(KeyCode::F))
        {
            animator.Play("Attack", true, 0.1f);
        }
    }

    void OnHitFrame()
    {
        // Срабатывает на отметке 0.35 секунды клипа Attack.
    }

    void OnClipFinished(const string &in clipName)
    {
        if (clipName == "Attack")
        {
            animator.Play("Idle", false, 0.15f);
        }
    }
}
```

`Play(clipName, once, blendTime)` запускает клип. Для типичного цикла
«одноразовое действие → постоянная поза/цикл» вместо ручного переключения в
`onClipFinished` можно вызвать:

```java
animator.PlayQueue("Attack", "Idle", false, 0.15f);
```

`PlayQueue` всегда проигрывает первый клип (`Attack`) один раз, а после его
завершения автоматически запускает второй (`Idle`). Параметр `nextOnce` задает,
будет ли второй клип одноразовым: `false` (по умолчанию) зацикливает его,
`true` проигрывает один раз, после чего анимация останавливается. Это очередь
только из двух клипов, а не произвольный список.

Параметр `blendTime` передается при запуске первого клипа и смешивает его с
текущей позой. В текущей реализации переход от первого клипа ко второму
происходит без блендинга. Не вызывайте `Play()` из обработчика завершения
первого клипа, если полагаетесь на `PlayQueue`: новый `Play()` сбросит ожидающий
клип. `onClipFinished` при этом вызывается по завершении каждого одноразового
клипа, в том числе queued-клипа, если `nextOnce` равен `true`.

`addNotify(clipName, time, callback)` назначает callback на время в секундах от
начала клипа. `clearNotifies(clipName)` удаляет notify конкретного клипа,
`clearAllNotifies()` — все notify компонента. Notify срабатывают один раз за
проигрывание; при повторном запуске клипа они сбрасываются.

Чтобы реагировать на именованные события клипа, можно назначить
`animator.onAnimEvent` с сигнатурой
`void OnAnimEvent(const string &in eventName, const string &in eventParam)`.
Callback получает имя события и строковый параметр. Это не создает события:
он вызывается, если они уже есть в данных клипа. Для события, которое нужно
добавить из скрипта, используйте `addNotify`.

## Звук

Если у сущности настроен `AudioComponent`, используйте его для звука,
закрепленного за сущностью:

```java
AudioComponent@ audio = GetOwner().GetAudio();
if (audio !is null)
{
    audio.Play();
}
```

Для короткого звукового эффекта без компонента вызовите
`PlaySound("sounds/impact.wav")`. Путь задается относительно `assets`.
`AudioComponent` использует файл, указанный в Inspector; его `Play()` начинает
воспроизведение настроенного звука.

## Частицы, билборды и декали

Функции эффектов доступны в пространстве имен `ParticleSystem`. Например,
можно запускать частицы в точке попадания:

```java
void OnHit(Vector3 point, Vector3 normal)
{
    ParticleSystem::SpawnSparks(point, normal, 5);
    ParticleSystem::SpawnSmoke(point, 1);
}
```

Также есть `SpawnBlood(position, normal, count)` и
`SpawnDust(position, count)`.

Для эффекта трасеров есть `SpawnTracer(start, end)`. Это создает билборд вытянутый вдоль заданного направления.

Для декали сначала загрузите текстуру из `assets`, затем используйте ее
идентификатор:

```java
int bulletHoleTexId = -1;

void start()
{
    bulletHoleTexId = SpriteRenderer::PreloadTexture("textures/bullet_hole.png");
}

void OnHit(Vector3 point, Vector3 normal)
{
    if (bulletHoleTexId >= 0)
    {
        float randomScale = Math::RandomFloat(6.0f, 8.0f);
        float lifespan = 60.0f;
        DecalManager::AddDecal(bulletHoleTexId, point, normal, randomScale, lifespan);
    }
}
```

Параметры `AddDecal`: идентификатор текстуры, позиция, нормаль поверхности,
размер и время жизни в секундах.

Для спрайта, ориентированного к камере,
используйте `SpriteRenderer::AddBillboard(textureId, position, scale, rotation)`.
Билборды добавляются только в очередь текущего кадра, поэтому добавляйте их
каждый кадр, пока они должны отображаться.

### Эффект в позиции кости

`getBoneWorldPosition(boneIndex)` возвращает мировую позицию начала кости по
последней рассчитанной позе аниматора. Например, можно привязать появление
вспышки к notify выстрела:

```java
class WeaponEffects : EntityScript
{
    private AnimatorComponent@ animator;
    private TransformComponent@ ownerTransform;
    int muzzleBoneIndex = 0;
    private int flashTexture = -1;

    void start()
    {
        @animator = GetOwner().GetAnimator();
        @ownerTransform = GetTransform();
        flashTexture = SpriteRenderer::PreloadTexture("textures/muzzle_flash.png");

        if (animator !is null)
        {
            animator.addNotify("Fire", 0.12f, @OnFireFrame);
        }
    }

    void OnFireFrame()
    {
        if (animator is null || ownerTransform is null) return;

        Vector3 muzzlePosition = animator.getBoneWorldPosition(muzzleBoneIndex);
        ParticleSystem::SpawnSparks(muzzlePosition, ownerTransform.GetForward(), 8);

        if (flashTexture >= 0)
        {
            float randomRot = Math::RandomFloat(0.1f, 6.28f);
            float randomScale = Math::RandomFloat(12.0f, 16.0f);
            SpriteRenderer::AddBillboard(flashTexture, muzzlePosition, randomScale, randomRot);
        }
    }
}
```

Замените `"Fire"` и `0.12f` на имя клипа и время кадра выстрела. API принимает
именно индекс кости, не ее имя: найдите индекс дульной кости в скелете модели и
задайте его в `muzzleBoneIndex`. Если индекс недействителен, движок выведет
предупреждение и вернет позицию сущности (для `-1` или индекса за пределами
скелета); если у Animator нет скелета, результат будет нулевым вектором.
`AddBillboard` ставит спрайт только в очередь текущего кадра, что удобно для
короткой вспышки; для более долгого эффекта добавляйте билборд в каждом кадре,
пока активен таймер эффекта.

Учтите, что notify вызывается во время обновления Animator до пересчета матриц
костей для нового кадра. Поэтому запрос позиции прямо из notify может вернуть
положение с предыдущего шага анимации. Если это заметно для эффекта, сохраните
в notify только флаг события, а позицию считайте отдельно после обновления
анимации.

## Сущности и физика

Включенный в редакторе API сцены позволяет искать сущности по имени или тегу:

```java
Entity@ target = GetScene().FindEntityWithTag("Enemy");
if (target !is null)
    print(target.GetName());
```

У `Entity` также есть `HasTag`, `AddTag`, `RemoveTag`, `GetScript<T>()` и
геттеры основных компонентов (`GetMovement`, `GetAnimator`, `GetAudio`,
`GetCollider`, `GetLight`, `GetTransform`). Глобальная функция
`FindEntityByName(name)` ищет сущность по имени в активной сцене.

### Raycast и сущность instigator

`Physics::Raycast(start, direction, distance, hit, ignore)` выпускает луч из
мировой точки `start` в направлении `direction` на заданную дистанцию.
Направление нормализуется движком. Функция возвращает `true`, если найдено
попадание; тогда `RaycastResult` содержит мировые `point`, `normal` и ссылку на
попавшую сущность `entity`. Сейчас Raycast проверяет слои `Static`,
`Interactive` и `Character Hitbox`, но не `Trigger`, `Projectile` или `Debris`.

Последний аргумент `ignore` — обязательная ссылка на сущность, чьи физические
тела нужно пропустить. Обычно это сам персонаж: тогда луч не попадет в его
коллайдер `MovementComponent`. Если оружие является отдельной сущностью, добавьте
в его скрипт публичное поле `Entity@ instigator` и назначьте в Inspector ссылку
на персонажа.

```java
class WeaponRaycast : EntityScript
{
    Entity@ instigator;
    private TransformComponent@ transform;

    void start()
    {
        @transform = GetTransform();
    }

    void Fire()
    {
        if (instigator is null || transform is null) return;

        RaycastResult hit;
        Vector3 start = transform.GetWorldPosition();
        Vector3 direction = transform.GetForward();

        if (Physics::Raycast(start, direction, 1024.0f, hit, instigator))
        {
            ParticleSystem::SpawnSparks(hit.point, hit.normal, 8);
            if (hit.entity !is null)
            {
                print(hit.entity.GetName());
            }
        }
    }
}
```

Вызывайте `Fire()` в момент выстрела. Проверяйте возвращаемое значение до
использования результата: при промахе попадания нет. Передача `ignore` исключает тела по
владельцу-физической сущности, поэтому передавайте именно персонажа, даже если
сам выстрел выполняет компонент или отдельная сущность оружия.

### Триггеры: подбор аптечки

Триггер — сенсорная зона, которая сообщает о входе персонажа в нее. Для аптечки добавьте `Collision` на сущность предмета, задайте размер коллайдера и установите флаг `Trigger`.

Назначьте callback на коллайдере самой аптечки через `SetOnTriggerEnter(collider, @OnTriggerEnter)`. Обработчик получает сущность, вошедшую в зону. В текущей реализации это событие вызывается для персонажа с `MovementComponent`, входящего в сенсор.

```java
class PlayerHealth : EntityScript
{
    int health = 50;

    void Heal(int amount)
    {
        health = Math::min(100, health + amount);
    }
}

class MedkitPickup : EntityScript
{
    private CollisionComponent@ collider;
    private bool collected = false;

    void start()
    {
        @collider = GetOwner().GetCollider();
        if (collider !is null)
            SetOnTriggerEnter(collider, @OnTriggerEnter);
    }

    void OnTriggerEnter(Entity@ other)
    {
        if (collected || other is null) return;

        PlayerHealth@ playerHealth = other.GetScript<PlayerHealth>();
        if (playerHealth is null) return;

        playerHealth.Heal(25);
        collected = true;
        GetOwner().active = false;
    }
}
```

Добавьте `PlayerHealth` на персонажа, а `MedkitPickup` — на аптечку. Флаг
`collected` защищает от повторного подбора; после успешного лечения сущность
аптечки деактивируется. `SetOnTriggerEnter` относится только к триггерам и не
вызывается Raycast; в скриптовом API сейчас доступен callback входа, но не
выхода из зоны.

## Полезные типы и функции

- `Vector3(x, y, z)`, арифметика векторов, `dot`, `distance`, `length`;
- `Math::RandomFloat`, `Math::RandomInt`, `Math::min`, `Math::max`,
  `Math::sin`, `Math::atan2`;
- `TransformComponent`: `GetPosition`, `SetPosition`, `GetWorldPosition`,
  `GetForward`, `GetRight`, `SetRotation`, `Rotate`, `Translate`;
- `LightComponent.intensity`, `Entity.active`;
- `print(text)` для вывода в Script Console.

Полный перечень зарегистрированных сигнатур движок генерирует в
`assets/scripts/as.predefined`. Некоторые группы API могут быть отключены в
конфигурациях, отличных от редактора.