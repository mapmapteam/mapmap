# MapMap

## User Experience Charter and Design Guidelines

_Proposal: November 27, 2026_\
_Revised: December 10, 2026_\
_Status: Draft for discussion_

## Introduction

This document establishes a common framework for the design and development of MapMap's user interface and user experience. It is intended for everyone contributing to the software, including developers, designers, translators and documentation contributors.

As MapMap evolves and new functionalities are introduced, it is important to maintain a coherent user experience across the application. This document provides a shared basis for making design decisions and evaluating proposed changes.

It builds upon the _MapMap User Experience Design Document_ developed by Alex Barry for MapMap 0.3, particularly its emphasis on simplicity, usability across different hardware configurations, and the spatial organization of the interface.

The document distinguishes between two levels:

* **Fundamental principles** establish the core commitments of MapMap with respect to user experience. All contributions to the software are expected to respect these principles.

* **Design guidelines** establish conventions and recommended approaches for putting these principles into practice. Departures from these guidelines may be appropriate when justified by a particular context or functionality.

The document describes the user experience we aim to achieve rather than the current state of the software. Discrepancies between these orientations and the existing implementation should be addressed progressively through the development roadmap.

The charter concerns user experience rather than technical implementation. Detailed interaction specifications, including mouse gestures and keyboard shortcuts, are maintained in a complementary [interaction guide](interaction-guide.md).

***

# Part I. User Experience Charter

## 1. Users and contexts of use

### 1.1. User profiles

MapMap is designed for a broad range of users, from people discovering video mapping for the first time to experienced media artists, performers and audiovisual technicians.

Like creative technologies such as Processing and Arduino, MapMap is conceived both as a pedagogical tool and as an environment for artistic and professional practice. Users should be able to become familiar with the software relatively quickly while continuing to develop increasingly sophisticated practices over time.

The needs of beginners and experienced users should not be considered in opposition to one another.

### 1.2. Working conditions

Video mapping often takes place under conditions that differ considerably from those of conventional computer workspaces. Users may be working in dark rooms, on temporary installations, with limited space and equipment. In many situations, a laptop and its built-in touchpad constitute the primary interface with the software.

Furthermore, users frequently direct their attention toward the physical surface onto which an image is projected rather than toward the computer screen itself.

These conditions should inform decisions concerning the readability of the interface, the size and placement of controls, and the amount of visual attention required to perform an operation.

### 1.3. Contexts of use

Four principal contexts inform the design of MapMap.

**Installations.** MapMap is used to configure audiovisual installations that may subsequently operate autonomously for periods ranging from a few hours to several months. Precision, efficiency during setup and stability during operation are particularly important in this context.

**Live performance.** MapMap is used as a performance tool, allowing artists to manipulate visual content in real time. Responsiveness, access to frequently used controls and continuity of the projection are essential.

**Workshops and community-based practices.** MapMap is used in educational and participatory activities involving people with diverse levels of technical experience, including children and communities working with limited technological resources. Projects such as KidZLab, LibreMapping and initiatives developed by Perte de Signal illustrate the importance of this context. Participants should be able to produce their first mapping within a few minutes, without extensive technical instruction. What appears on the screen should be understandable without the vocabulary of the trade or a strong command of the language of the interface, and a mistake should cost nothing.

**Higher education.** MapMap is used to teach video mapping and related artistic practices. Its interface should facilitate an understanding of the fundamental concepts of video mapping while providing opportunities to engage with more advanced functionalities, including extensions and communication with other software.

These contexts should serve as points of reference when evaluating new functionalities and changes to the interface.

## 2. Fundamental principles

The following principles constitute the foundation of MapMap's approach to user experience. They apply to all areas of the software, including functionalities provided through extensions.

### Principle 1. Accessibility and simplicity

MapMap must remain accessible to people with little or no experience with video mapping while supporting advanced artistic and professional practices.

Basic operations must be understandable and accessible without extensive documentation. The introduction of more advanced functionalities must not unnecessarily complicate these operations.

Simplicity should result from the organization and clarity of the interface rather than from limitations imposed on what users can accomplish.

### Principle 2. Priority of the projected image

The projected image is the primary outcome of working with MapMap.

The software must maintain a clear distinction between the interface through which users configure and manipulate visual content and the output through which this content is presented.

Interface elements, notifications, error messages and editing controls must not appear on the projected image unless explicitly requested by the user.

### Principle 3. Direct manipulation

Users must be able to manipulate visual objects directly whenever the nature of the operation permits it.

Common operations, such as moving a layer or modifying its geometry, should not require navigating through menus, selecting specialized tools or entering numerical values.

Direct manipulation must be complemented by mechanisms for precise adjustments.

### Principle 4. Reversibility and experimentation

MapMap must support experimentation by allowing users to recover from unintended operations.

Modifications to a project must be reversible wherever technically possible. Users should be able to explore different configurations without fear of losing their work.

Operations whose consequences cannot be reversed must be clearly identified and protected against accidental activation.

### Principle 5. Continuity of operation

MapMap must support uninterrupted operation in the context of installations and live performances.

Interactions with the interface, configuration changes, notifications, errors and background processes must not unnecessarily interrupt the projected image.

The design of the interface must take into consideration the consequences of unintended operations in public presentation contexts.

### Principle 6. Consistency

MapMap must provide a coherent user experience across the application.

Equivalent objects, operations and states must be represented through consistent terminology, controls, icons and interaction mechanisms.

Consistency must be maintained both within the core application and across the functionalities introduced through extensions.

### Principle 7. Established conventions

MapMap must follow established conventions before introducing its own.

When an interaction is designed, the conventions of the operating system come first, followed by those commonly adopted by comparable creative software, then by those already present in MapMap.

A new convention must be introduced only when none of these provides an appropriate answer, and the reasons for it must be documented.

### Principle 8. Stability of the interface

The elements of the interface must remain where users expect to find them.

A control must not move, appear or disappear according to what is selected. A command that cannot be used at a given moment must remain visible, in a disabled state, in its usual place.

The window must reopen in the arrangement in which the user left it.

### Principle 9. Discoverability

Users must be able to discover the functionalities of MapMap without prior knowledge of specialized gestures or keyboard shortcuts.

Shortcuts and other accelerated forms of interaction should complement, rather than replace, clearly identifiable interface controls.

The interface must communicate the availability and purpose of its functionalities.

### Principle 10. Visibility of system states

The interface must provide sufficient information for users to understand the current state of the software and the consequences of their actions.

Important states, such as the selection, visibility or locking of a layer, must be readily identifiable.

Visual information essential to the use of the software must not rely exclusively on color.

### Principle 11. Cross-platform and hardware accessibility

MapMap must provide a coherent user experience across its supported operating systems: GNU/Linux, macOS and Windows.

All essential functionalities must be accessible using a laptop keyboard and touchpad. Additional equipment, such as a mouse, a second monitor or a hardware controller, should enhance the user experience rather than constitute a prerequisite.

The interface must accommodate different display configurations and languages.

### Principle 12. Interoperability

MapMap must be conceived both as a standalone creative tool and as a component of more complex audiovisual systems.

Whatever can be changed through the graphical interface must also be controllable externally, through interfaces such as OSC, MCP and hardware controllers.

An operation or a parameter must carry the same name in the graphical interface and in external control interfaces, which must remain consistent with its terminology and conceptual model.

***

# Part II. Design Guidelines

The following guidelines establish common approaches to the design of MapMap's user interface. They translate the fundamental principles into more specific recommendations concerning the conceptual model, spatial organization, interaction mechanisms and visual design of the application.

They should be followed by default. Exceptions should be justified in relation to the fundamental principles and the particular context of use.

Most guidelines are written with _should_. A small number are written with _must_ or _never_: these are rules that can be verified without interpretation, and they are not open to case-by-case exceptions.

## 3. Foundations of user experience design

The design guidelines presented in this document draw upon a number of established concepts in human-computer interaction (HCI) and user experience (UX) design.

Some of these concepts originate in experimental psychology and describe measurable aspects of human behavior. Others constitute more general design principles or usability heuristics. They provide a basis for making informed design decisions and should be considered in relation to the specific contexts in which MapMap is used.

### 3.1. Jakob's law: established interaction conventions

**Definition.** Jakob's law, formulated by usability researcher Jakob Nielsen, states that users develop expectations about how an interface should function based on their previous experiences with other interfaces. Adopting familiar conventions reduces the effort required to learn a new application.

**Application to MapMap.** Users approach MapMap with habits developed through their experience with other software. This includes general-purpose applications as well as specialized creative tools such as TouchDesigner, Resolume, MadMapper, Millumin, Max, After Effects, Photoshop and Illustrator.

When designing an interaction, consideration should be given, in order, to:

1. Conventions established by the operating system.

2. Conventions commonly adopted by comparable creative software.

3. Existing conventions within MapMap.

New conventions are introduced only when none of these provides an appropriate answer (see Principle 7).

For example, using the arrow keys to move a selected object by a small increment, and combining them with Shift for larger increments, follows a convention found in several creative applications. Similarly, users should not need to learn a new keyboard shortcut for standard operations such as saving a project.

### 3.2. Fitts's law: size and proximity of controls

**Definition.** Fitts's law (Fitts, 1954) describes the relationship between the time required to reach a target, its size and its distance from the starting position. Larger and closer targets can generally be reached more rapidly and accurately than smaller or more distant ones.

```
   far and small: slow              near and big: fast
   +---------------------------+    +---------------------------+
   |                      [x]  |    |                           |
   |                           |    |        +---------+        |
   |                           |    |     ^  | target  |        |
   |  ^                        |    |        +---------+        |
   +---------------------------+    +---------------------------+
```

**Application to MapMap.** Fitts's law is particularly relevant to the spatial organization of an interface in which users frequently move between lists, property panels and visual editors.

In practical terms:

* Frequently used controls should be sufficiently large and easy to access.

* Related controls should be grouped together.

* Controls associated with a particular object should be positioned near that object.

* Frequently repeated operations should not require unnecessary movements across the interface.

* Sufficient space should be provided between interactive elements to reduce accidental activation.

* Destructive operations should be separated from frequently used controls.

Context menus constitute one application of Fitts's law because they provide access to relevant commands directly under the pointer.

These considerations are particularly important when working with a touchpad or under conditions of limited visibility.

### 3.3. Hick-Hyman law: organization of choices

**Definition.** The Hick-Hyman law (Hick, 1952; Hyman, 1953), also commonly referred to as Hick's law, describes the relationship between the time required to select a response and the amount of information involved in choosing between alternatives. Under comparable conditions, increasing the number of possible alternatives generally increases the time required to make a choice.

**Application to MapMap.** Menus, toolbars and property panels should be organized so that users can identify relevant operations without having to examine large sets of unrelated commands.

This does not necessarily imply reducing the number of functionalities available in the software. Rather, it concerns the manner in which functionalities are organized and presented.

In practical terms:

* Related commands should be grouped together.

* Frequently used operations should be easy to distinguish from less frequently used ones.

* Toolbars should contain a limited number of controls.

* Menus should be organized into meaningful categories.

* Specialized functionalities should not unnecessarily complicate common workflows.

Reducing the number of visible options should not come at the expense of discoverability or require users to navigate through an excessive number of menus.

### 3.4. Recognition rather than recall

**Definition.** Recognition rather than recall is a usability heuristic according to which an interface should minimize demands on the user's memory. Identifying a visible object or operation generally requires less cognitive effort than retrieving the same information from memory without contextual cues.

**Application to MapMap.** Users should be able to discover an operation through the interface rather than having to remember a specific gesture or keyboard shortcut.

Menus, labels, tooltips and visual indicators contribute to this objective.

For example, a user who wishes to duplicate a layer should be able to locate the Duplicate Layer command in the interface. Once familiar with the operation, they may choose to use its keyboard shortcut instead.

Similarly, the state of a layer should be visible in the layer list rather than requiring the user to remember whether they previously locked or hid it.

### 3.5. Direct manipulation

**Definition.** Direct manipulation is an interaction paradigm in which users operate directly on visible representations of objects and receive immediate feedback on the consequences of their actions. It is generally associated with incremental and reversible interactions.

**Application to MapMap.** Users should be able to interact with layers and their geometry directly within the input and output editors.

Moving a layer, for example, should consist of selecting and dragging it rather than navigating through a menu or activating a separate movement tool.

Numerical controls complement direct manipulation by allowing more precise adjustments. They should not replace direct manipulation for common operations.

### 3.6. Progressive disclosure

**Definition.** Progressive disclosure is a design strategy that consists of presenting essential information and functionalities first while making more specialized or advanced options available when needed. Its purpose is to manage the complexity of an interface without limiting its capabilities.

**Application to MapMap.** Users discovering the software should be able to concentrate on the fundamental operations of video mapping: importing a source, creating a layer and positioning it on the output.

More advanced functionalities, such as effects, external control interfaces, timelines or specialized tools provided through extensions, should remain accessible without necessarily being displayed at all times.

Configurable workspaces, collapsible sections and optional panels can contribute to this approach.

Progressive disclosure should not result in making advanced functionalities unnecessarily difficult to locate.

### 3.7. Visibility of system status and feedback

**Definition.** The visibility of system status is a usability principle according to which an interface should provide timely and understandable information concerning the state of the system, the operations it is performing and the consequences of the user's actions.

**Application to MapMap.** Users should be able to determine, without performing additional operations:

* Which objects are selected.

* Which layers are visible, hidden, locked or soloed.

* Whether a source is playing.

* Whether an operation is in progress.

* Whether an error has occurred.

Feedback should also help users anticipate the consequences of an interaction. Changes to the cursor or the highlighting of a vertex under the pointer, for example, can communicate which operation will take place when the user clicks or drags.

### 3.8. User control, error prevention and recovery

**Definition.** User control refers to the ability of users to initiate, interrupt, modify and reverse their interactions with a system. Error prevention concerns the design of interactions in ways that reduce the likelihood of unintended operations. Error recovery concerns the ability to return to a satisfactory state when an error occurs.

**Application to MapMap.** These principles are particularly important in creative contexts, where users frequently experiment with different configurations, and in performance contexts, where an error can have immediate consequences for an audience.

MapMap should prioritize reversible operations, clear feedback and the ability to cancel interactions in progress.

Where an operation can be undone, a confirmation dialog is generally unnecessary. Where its consequences cannot be reversed, appropriate safeguards should be introduced.

The aim is to prevent consequential errors without unnecessarily interrupting creative work.

## 4. Conceptual model and terminology

### 4.1. Terminology

A consistent vocabulary should be used throughout the interface, documentation, tooltips, messages and external control interfaces.

| Term          | Definition                                                                          | Terms to avoid                 |
| ------------- | ----------------------------------------------------------------------------------- | ------------------------------ |
| Source        | Visual content, such as an image, video, camera input, solid color or Syphon input. | Paint, media, texture          |
| Layer         | An element that maps visual content onto the output.                                | Mapping, item                  |
| Group         | A named collection of layers or groups that can be manipulated collectively.        | Folder, container, composition |
| Effect        | An operation that modifies the visual content of a source, layer or group.          | Filter, FX, shader, plugin     |
| Shape         | The geometry associated with a layer.                                               |                                |
| Vertex        | A point defining the geometry of a shape.                                           | Control point, node, corner    |
| Handle        | An interactive control used to rotate or scale a layer.                             |                                |
| Input editor  | The area in which users define the portion of a source used by a layer.             | Input view, source view        |
| Output editor | The area in which users position and transform layers on the output.                | Destination                    |
| Output window | The window used to display the projected image.                                     |                                |
| Library       | The area in which users choose what they apply to a project, such as sources and effects. | Media bin, bin, browser, assets |
| Project       | The document containing the user's work in MapMap.                                  | Mapping project                |

Internal names used in the implementation of the software may differ from this vocabulary for historical or technical reasons. Such differences should not extend to the user interface.

### 4.2. Sources, layers and shapes

The layer constitutes a central element of MapMap's conceptual model. It establishes a relationship between three elements:

* A **source**, which provides the visual content.

* An **input shape**, which defines the portion of the source to be used.

* An **output shape**, which determines the position and geometry of the resulting image on the output.

The correspondence between the vertices of the input and output shapes allows users to adapt visual content to the geometry of a physical projection surface.

```
       Source                    Layer                  Projection surface
  +---------------+                                    +--------------------+
  |               |    input shape    output shape     |                    |
  |   +------+    |     +------+        ______         |       ______       |
  |   | part |--------> |      | ----> /     /  -------------> /     /      |
  |   +------+    |     +------+      /_____/          |      /_____/       |
  |               |                                    |                    |
  +---------------+   chosen in the   placed in the    +--------------------+
                      input editor    output editor
```

The interface should make the following relationships understandable:

* A source can be associated with several layers, while each layer is associated with one source.

* Modifications to a source affect all layers associated with it.

* Deleting a layer never deletes its source.

* Each layer has a shape type and its own properties, including opacity.

* Layers based on solid colors do not require an input shape.

* Layers have individual states, including visibility, solo and lock.

* The order of layers in the interface corresponds to their visual stacking order, with the uppermost layer appearing at the top of the list.

* The input and output editors provide complementary representations of the same layer.

Selection should be synchronized between the two editors, including the identification of corresponding vertices.

### 4.3. Groups

Groups allow users to organize layers hierarchically and perform operations on several layers collectively. A group may contain both layers and other groups.

The term _group_ is preferred over _folder_ because grouping has consequences beyond the visual organization of elements in a list.

Where appropriate, groups should provide access to the same operations and states as individual layers. For example, hiding a group should affect the visibility of its contents.

The interface should distinguish between the individual state of a layer and a state inherited from a group to which it belongs.

### 4.4. Effects

Effects modify the visual content of a source, layer or group. Multiple effects can be applied successively to the same element.

The organization of effects should be consistent throughout the application. Users should encounter similar controls and interactions when adding, configuring, reordering, disabling or removing effects.

The order presented in the interface should correspond to the order in which effects are applied.

Technical concepts such as shaders should not unnecessarily enter the vocabulary of the interface. Depending on their function, shader-based functionalities may be presented as effects, sources or other appropriate elements of MapMap's conceptual model.

The following diagram summarizes the two structures: a hierarchy of groups and a stack of effects.

```
   a hierarchy                        a stack

   Group                              Layer (or group, or source)
     Layer                              effect 1
     Layer                              effect 2
     Group                              effect 3
       Layer
   Layer
```

## 5. Organization of the interface

### 5.1. Functional areas

The interface should be organized into distinct functional areas. Although these areas may be arranged differently according to users' needs, their respective functions should remain consistent.

| Area          | Function                                                                                      |
| ------------- | --------------------------------------------------------------------------------------------- |
| Commands      | Access to the application's commands through the menu bar and toolbar.                        |
| Library       | Selection of what is applied to a project: sources, effects and, eventually, other elements such as masks. |
| Layers        | Management and selection of layers and groups, including their order and states.              |
| Editors       | Direct manipulation of visual content and mapping geometry.                                   |
| Properties    | Configuration of the properties of selected elements.                                         |
| Tools         | Project-level functionalities such as timelines, scenes, audio tools, prompts and consoles.   |
| Configuration | Application preferences and the configuration of extensions and communication protocols.      |
| Status        | Contextual information concerning the current state of the application and recent operations. |

### 5.2. Spatial organization

The organization of the interface should reflect, whenever possible, the flow of visual information through the software: from sources to layers to output.

The following guidelines apply:

* The input and output editors should occupy the largest portion of the workspace.

* The output editor should preferably be placed above the input editor: the top of the window is what users look at first.

* The library and the layer list should preferably be located on the same side of the editors to minimize unnecessary movements across the interface.

* The list most frequently used in conjunction with the editors should be positioned closest to them.

* Properties should be displayed near the elements to which they relate.

* Panels should not obstruct the editors without an explicit action from the user.

* In accordance with Principle 8, controls keep their place when the selection changes.

The following plan is an example of such an organization, not a prescription.

```
 +-----------------------------------------------------------------------+
 | Commands: all of them (menu bar), the frequent few (toolbar)          |
 +-------------+---------------+-----------------------------------------+
 |             |               |                                         |
 | Library     | Layers        |  Editors                                |
 |             |               |                                         |
 | what can be | what goes on  |    output editor                        |
 | chosen:     | the surface,  |    input editor                         |
 | sources,    | in order      |                                         |
 | effects,    +---------------+    the picture, and the hands on it     |
 | masks...    | Properties    |                                         |
 |             | of what is    |                                         |
 |             | selected      |                                         |
 +-------------+---------------+-----------------------------------------+
 | Tools: timeline, scenes, prompt, audio, console...                    |
 |        one at a time or side by side                                  |
 +-----------------------------------------------------------------------+
 | Status: what just happened, the numbers of the moment                 |
 +-----------------------------------------------------------------------+

        from left to right: what can be chosen, the layers, the picture

        Configuration (preferences, extensions) is apart from the plan:
        a place opened on demand, see below
```

### 5.3. Selection and properties

Selection should be consistent across the various areas of the interface. Selecting an element in one area should update its representation and associated properties elsewhere in the application.

Parameters that can be manipulated directly in the editors should also be available as numerical values in the corresponding property panel.

Frequently modified states, such as layer visibility, solo and lock, should be directly accessible from the corresponding list rather than requiring access to the property panel.

### 5.4. Workspace configuration

Users should be able to configure their workspace according to the nature of their activities. For instance, tools required during installation setup may be hidden during a performance.

Specialized tools, whether integrated into MapMap or provided by extensions, should follow a common approach to their organization, activation and layout.

Workspace arrangements, including the visibility and dimensions of panels, should be preserved between sessions.

### 5.5. Properties, project settings and preferences

A clear distinction should be maintained between three types of parameters:

| Type                    | Examples                                                |
| ----------------------- | ------------------------------------------------------- |
| Object properties       | Layer opacity, source volume, effect parameters         |
| Project settings        | Output resolution, settings specific to an installation |
| Application preferences | Interface language, theme, interaction preferences      |

Application preferences and extension settings should be accessible from a common configuration area.

The interface should communicate whether a setting is stored with the project or retained locally on the computer. This distinction should be established according to the nature of each setting.

## 6. Organization of commands

When introducing a command, its location should be determined according to its purpose, frequency of use and relationship to other elements of the interface.

| Type of functionality                       | Recommended location                        |
| ------------------------------------------- | ------------------------------------------- |
| Application or project command              | Menu bar                                    |
| Command associated with a particular object | Menu bar and context menu                   |
| Frequently used command                     | Menu bar, toolbar and keyboard shortcut     |
| Frequently modified object state            | Control directly associated with the object |
| Object parameter                            | Property panel                              |
| Application preference                      | Configuration area                          |
| Project-specific setting                    | Appropriate project menu or panel           |

These locations are not necessarily mutually exclusive. For instance, soloing a layer may be performed through the menu bar, a context menu, a keyboard shortcut or a control in the layer list.

In contrast, parameters such as opacity should have a clearly identifiable location within the property panel.

A command that modifies or deletes an object must never be available only as a button on a line of a list, where a slip of the finger is enough to activate it.

### 6.1. Menu bar

The menu bar should constitute the primary reference for the commands available in MapMap.

A possible organization is:

_File | Edit | View | Source | Layer | Output | Window | Help_

The precise organization may evolve with the introduction of new functionalities.

General recommendations:

* Commands should be located in the menu corresponding to their principal function or the type of object on which they operate.

* All application commands must be accessible through the menu bar.

* Menus should contain approximately twelve items or fewer.

* Related commands should be organized into groups of approximately two to five items, using separators.

* Multiple levels of nested submenus should be avoided.

* Command labels should generally begin with a verb, followed by the object where appropriate (e.g., "Duplicate Layer").

* Commands associated with a state should indicate the current state through a check mark (e.g., "Full Screen" or "Test Signal").

* An ellipsis (…) should indicate that additional information is required before a command can be executed.

* Unavailable commands must remain visible in a disabled state, except when a functionality is not supported on the current operating system.

* Standard commands such as Preferences, About and Quit should follow operating system conventions.

### 6.2. Context menus

Context menus provide direct access to commands associated with a particular object.

* A context menu should contain only commands relevant to the object under the pointer.

* These commands must also be accessible through the menu bar: a command never exists only in a context menu.

* The context menu of an object should remain consistent across its various representations in the interface.

* Right-clicking on an unselected object should select it before opening its context menu.

* When objects overlap, the context menu should initially concern the uppermost object, while providing access to underlying objects where appropriate.

* Context menus should generally contain no more than ten commands.

* Frequently used commands should be positioned toward the top of the menu.

* Destructive operations should be placed at the bottom, separated from other commands.

For example, the context menu of a layer could be organized as follows:

```
        pointer
          \
           +----------------------+
           | Duplicate    Ctrl+D  |   most used first, nearest to the pointer
           | Rename           F2  |
           | Change Source      > |
           |----------------------|
           | Raise                |
           | Lower                |
           |----------------------|
           | Lock                 |
           | Hide                 |
           | Solo                 |
           |----------------------|
           | Delete          Del  |   what destroys: last, apart
           +----------------------+
```

### 6.3. Toolbar

The toolbar should provide access to a limited number of commands that users perform repeatedly during a working session. Its purpose is not to reproduce the contents of the menu bar.

Functionalities such as adding sources and layers, controlling playback, displaying a test signal or entering full screen are appropriate candidates for inclusion in the toolbar.

Commands such as New, Open and Save are generally used less frequently and can be accessed through the menu bar and standard keyboard shortcuts.

The toolbar should:

* Contain no more than approximately ten to twelve buttons.

* Organize commands into functional groups.

* Use a single control for complementary operations, such as Play/Pause.

* Provide tooltips identifying the corresponding commands and keyboard shortcuts.

The introduction of a new toolbar button should be justified by the frequency and context in which the associated command is used.

## 7. Icons and interactive controls

### 7.1. Choice of controls

Icons contribute to a compact interface, but their meaning should not be assumed to be self-evident.

The following table provides a reference for selecting appropriate interface controls.

| Control                    | Recommended use                                                                                     |
| -------------------------- | --------------------------------------------------------------------------------------------------- |
| Icon                       | Frequently used command with a widely recognized or visually self-explanatory representation.       |
| Icon and text              | Frequently used command whose icon may require explanation.                                         |
| Text                       | Infrequently used commands or commands without a clear visual representation.                       |
| Group of buttons           | Two to five mutually exclusive options that users switch between frequently.                        |
| Grid of thumbnails         | Choice among elements that are recognized by their appearance, such as sources, effects or masks.  |
| Drop-down list             | Larger sets of options, dynamically changing options or infrequently modified selections.           |
| Checkbox                   | Binary setting within a property or configuration panel.                                            |
| Slider and numerical field | Parameters adjusted visually but also requiring precise input, such as opacity or volume.           |
| Numerical field            | Parameters generally entered or adjusted numerically, such as position, dimensions or subdivisions. |

Icons presented without text must always be accompanied by a tooltip.

### 7.2. Icon design

Icons should belong to a coherent visual family, sharing common proportions, line weights, corner radii and alignment conventions.

Where possible, icons should directly represent the objects or operations to which they refer rather than relying on culturally specific metaphors.

A given icon should have a consistent meaning throughout the interface. Icons should remain legible across different display densities.

Text must never be incorporated into icons. A letter or a word belongs to one language and cannot be translated with the rest of the interface. It is of no help to children who do not read yet, nor to people who do not read the language of the interface. It also becomes difficult to read at small sizes, particularly for users with reduced vision.

The following dimensions provide a general reference:

| Location        | Icon dimensions | Minimum interactive area |
| --------------- | --------------- | ------------------------ |
| Lists and menus | 16 × 16 px      | 24 × 24 px               |
| Toolbar         | 24 × 24 px      | 32 × 32 px               |

### 7.3. Representation of states

The representation of toggleable states should account for their default behavior.

| Default state                            | Recommended representation                                                                      |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Active by default (e.g., visibility)     | A distinct, visually subdued icon for the inactive state, such as an eye with a strike-through. |
| Inactive by default (e.g., lock or solo) | The same icon in both states, in the color of the other icons; activation is indicated by a darker background behind it. |

A state must never be distinguished by a change in brightness alone.

## 8. Interaction guidelines

Detailed mouse gestures and keyboard shortcuts are defined in the complementary [interaction guide](interaction-guide.md).

### 8.1. Direct manipulation and interaction modes

Direct manipulation should constitute the primary means of interacting with visual objects in the editors.

Interaction modes should be avoided when a functionality can be implemented through direct manipulation. When modes are necessary, their current state should be clearly identifiable.

For example, a transformation handle with different modes for rotation and scaling is preferable to a series of separate editing tools that users must select before interacting with a layer.

A mode associated with a particular object should not unnecessarily alter interactions elsewhere in the interface.

### 8.2. Mouse and touchpad

Mouse and touchpad interactions should follow a consistent set of conventions.

| Interaction                                 | Recommended function                                                              |
| ------------------------------------------- | --------------------------------------------------------------------------------- |
| Primary click                               | Selection                                                                         |
| Primary click and drag                      | Direct manipulation                                                               |
| Secondary click                             | Context menu, and nothing else                                                    |
| Scroll wheel or equivalent touchpad gesture | Navigation within the view                                                        |
| Modifier keys                               | Consistent variations of an interaction, such as constraints or larger increments |

Navigation within the editors should remain independent from the manipulation of layers and their geometry. Moving within an editor must never alter the project or its selection.

The secondary button must not be used for anything other than opening a context menu. In particular, it never drags.

Scrolling over a numerical field must not modify its value unless the field has keyboard focus.

Gestures requiring a middle mouse button, a double-click or a long press should have an accessible alternative. No gesture must require holding a key other than Shift, Ctrl or Alt: laptops commonly disable their touchpad while another key is pressed.

Each modifier key should keep a single role throughout the interface.

| Modifier   | Role during a pointer interaction                                                                         | Role with the arrow keys           |
| ---------- | --------------------------------------------------------------------------------------------------------- | ---------------------------------- |
| Shift      | Constraint: a straight line, regular steps, notable values                                                | Larger increments                  |
| Ctrl/Cmd   | Fine motion                                                                                               | Smaller increments                 |
| Alt/Option | The other state of an option that affects the interaction, such as sticky vertices, while the key is held | The same option, applied on demand |

Alt is the most fragile of the three modifiers, because operating systems and window managers also rely on it. Its use is therefore restricted:

* Alt is used only while held during a pointer interaction, or together with a non-character key such as an arrow. It must not be combined with a letter or a digit, nor with Ctrl (see section 8.3).

* Alt must never be the only way to reach a function. The option it inverts has a command in a menu.

* An interaction must accept Alt pressed after it has begun as well as before, and respond at once when the key is pressed or released. Some desktops reserve Alt combined with a drag for moving windows.

* Releasing Alt during or after an interaction must not move the keyboard focus to the menu bar.

* While an interaction that Alt can alter is in progress, the interface should state what the key does, for example in the status bar.

* On macOS, the key is Option, and the documentation should name it so.

An interaction in progress must be cancellable, restoring the state that existed before it began.

### 8.3. Keyboard shortcuts

Standard operating system shortcuts must retain their conventional meanings, including those associated with opening and saving files, undoing and redoing operations, copying and pasting, and zooming.

Shortcuts specific to MapMap should follow a coherent structure.

| Key family                                                          | Recommended function                                                      |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| Ctrl/Cmd + letter                                                   | Application commands                                                      |
| Ctrl/Cmd + Shift + letter                                           | Variants of application commands or less frequently used setup operations |
| Arrow keys, Tab, Escape, Delete, Backspace, Space and function keys | Standard navigation, editing and contextual interactions                  |
| Unmodified letters and digits, including combinations with Shift    | User-assignable controls                                                  |

Reserving unmodified letters and digits for user assignments is particularly important in the context of live performance. MapMap must never assign these keys to its own commands, so that a key chosen by a user keeps working in every later version.

Additional guidelines:

* Whenever possible, the letter used for a shortcut should correspond to the English verb describing the operation.

* Shortcuts should remain consistent across translations.

* Variants of a command should use related shortcuts when available (e.g., Ctrl/Cmd+S for Save and Ctrl/Cmd+Shift+S for Save As).

* Combinations involving Ctrl+Alt or Alt and a letter must not be used, because of potential conflicts with operating system shortcuts and international keyboard layouts. Alt may be combined with non-character keys such as the arrows, within the limits set in section 8.2.

* Operations used frequently during a performance should not require complex combinations of modifier keys.

* Standard contextual keys should retain their familiar meanings.

* A key pressed while the user is typing in a field or a dialog must not trigger a shortcut.

* A single key must never delete, close or reset anything in a way that Undo cannot restore.

* Infrequently used commands do not necessarily require a keyboard shortcut.

* Shortcuts requiring keys absent from some laptop keyboards should have accessible alternatives.

Shortcuts should be indicated alongside their corresponding commands in menus, in toolbar tooltips and in a centralized keyboard shortcut reference accessible through the Help menu.

### 8.4. Cross-platform conventions

Differences between operating systems should generally be limited to conventions established by the operating systems themselves.

These include:

* The use of Ctrl on Windows and GNU/Linux and Cmd on macOS, where appropriate.

* The location of application menus.

* Standard file dialogs.

* The order and organization of dialog buttons.

* Standard operating system shortcuts.

Interactions that conflict with system-level gestures or shortcuts on one of the supported platforms should generally be avoided across all platforms.

### 8.5. Undo and confirmation

A single interaction should correspond to a single operation in the undo history.

For example, dragging a vertex through several intermediate positions should be treated as one operation rather than a succession of individual modifications.

Confirmation dialogs must not be used for operations that can be undone. Deleting a layer should normally remove it immediately, while allowing the user to restore it through Undo.

Confirmation should be reserved for operations with potentially irreversible consequences, such as overwriting a file or closing an unsaved project.

## 9. Feedback, errors and dialogs

### 9.1. Visual feedback

The interface should communicate both the current state of the application and the operations available to the user.

* Selected elements should be represented consistently across lists and editors.

* Editing controls, such as vertices and outlines, should remain visible over both light and dark visual content.

* Important states should be communicated through a combination of icons, outlines, shapes and colors.

* Interactive elements should provide appropriate feedback before activation, for example by highlighting a vertex under the pointer.

* The appearance of the cursor should communicate the type of interaction available under the pointer.

### 9.2. Status information

The status bar should provide contextual information without occupying a significant portion of the workspace.

Relevant information may include:

* The most recent operation.

* The current zoom level.

* The position of the pointer.

* The current frame rate.

The status bar should complement, rather than replace, visual feedback provided elsewhere in the interface. It must never be the only place where an error is reported.

### 9.3. Error messages

Error messages should explain the nature of the problem and, whenever possible, suggest a way to resolve it.

For example:

_"This video cannot be read because the file is missing. Choose another file…"_

This is preferable to a generic error message or an implementation-specific error code.

Errors associated with particular objects should be communicated in relation to those objects. An error affecting one source or layer should not unnecessarily interfere with the operation of other elements.

Operations that take more than approximately one second should provide an indication of progress or ongoing activity.

### 9.4. Dialog boxes

Dialog boxes interrupt the user's workflow and should be reserved for situations in which the software requires additional information or an explicit decision.

* Parameters should preferably be modified directly in property or configuration panels.

* Changes should take effect immediately, without requiring a separate Apply operation, whenever appropriate.

* Dialog buttons should identify the actions they perform (e.g., Save, Don't Save, Cancel).

* The safest option should be selected by default.

* Dialog boxes must never appear over the projected image.

* When the output occupies the only available screen in full screen mode, dialogs should not appear unless explicitly requested by the user.

## 10. Language and localization

User-facing text should be concise, accessible and consistent with the terminology established in this document.

Text should describe operations and states from the perspective of the user rather than that of the implementation of the software.

The following conventions apply to the English-language interface:

| Element                        | Convention                     | Example                         |
| ------------------------------ | ------------------------------ | ------------------------------- |
| Menu items, buttons and titles | Title case                     | Add Mesh Layer                  |
| Tooltips and descriptions      | Sentence case                  | Add a mesh layer to the project |
| State labels                   | Name of the state              | Full Screen                     |
| Numerical values               | Consistent units and precision | 90°, 50%, 120 px                |

Unnecessary abbreviations, technical jargon and exclamation marks should be avoided.

Tooltips should provide useful information concerning a command, its function or its associated shortcut rather than simply repeating its label.

All user-facing text must be translatable. Interface layouts should accommodate variations in text length between languages, including increases of approximately 40 percent relative to the English text.

## 11. Visual design and accessibility

### 11.1. Color and contrast

The visual design of MapMap should support the manipulation and observation of visual content. The interface itself should remain relatively neutral.

* A dark theme should be used by default, reflecting the conditions in which video mapping is frequently performed.

* The interface should primarily use neutral or desaturated colors.

* Saturated colors should be reserved for communicating meaningful information, such as selection, focus, errors and active playback states.

* Color must never be the sole means of distinguishing important system states.

The following minimum contrast ratios provide a reference for the visual design:

| Element                                                             | Minimum contrast ratio |
| ------------------------------------------------------------------- | ---------------------- |
| Text against its background                                         | 4.5:1                  |
| Interactive icons and control boundaries against their surroundings | 3:1                    |

The specific color palette should be determined through the development of the visual identity of the interface.

### 11.2. Typography, dimensions and spacing

Text should remain legible under the working conditions associated with video mapping, including when the computer is not positioned directly in front of the user.

As a general guideline:

* Text should not be smaller than 11 points.

* Interactive targets should not be smaller than 24 pixels.

* A consistent scale should be adopted for typography, spacing, margins and the dimensions of interface elements.

Accessibility preferences, such as increased text size, larger interactive controls or enhanced contrast, may complement the default interface. However, the default configuration should itself meet reasonable accessibility requirements.

***

# Part III. Applying the Charter

## 12. Evaluating proposed changes

The following questions are intended to assist contributors when introducing new functionalities or modifying existing ones.

### 12.1. User experience

* Does the proposed functionality respond to an identifiable user need?

* Have the relevant contexts of use been considered?

* Can an existing functionality be improved rather than introducing a redundant one?

* Does the proposed functionality remain accessible to inexperienced users?

* Is it consistent with the fundamental principles of the charter?

### 12.2. Interface design

* Does the proposed interaction follow established conventions?

* Are its terminology, location, iconography and controls consistent with the rest of the application?

* Is the functionality discoverable without prior knowledge of a shortcut or gesture?

* Does the interface provide appropriate feedback?

* Are the relevant accessibility and localization guidelines respected?

### 12.3. Interaction and operation

* Can the operation be undone where appropriate?

* Is the functionality accessible using a laptop and touchpad?

* Have potential conflicts with operating system shortcuts and gestures been considered?

* Can relevant operations and parameters be accessed through external control interfaces?

* Have the consequences of accidental activation during a live performance been considered?

* Does the functionality preserve the continuity of the projected image?

### 12.4. Testing and documentation

* Has the interaction been tested using both a mouse and a touchpad?

* Have the particularities of the supported operating systems been taken into consideration?

* Have the relevant changes been documented in the interaction guide, keyboard shortcut reference and changelog?

## 13. Exceptions and revisions

The design guidelines are intended to provide a common basis for decision-making rather than to prescribe a solution to every possible situation.

When a proposed design departs from a guideline, the reasons for this departure should be discussed and documented. Such a decision should be justified in relation to the contexts of use and the fundamental principles of the charter. A rule written with _must_ or _never_ is changed through a revision of the charter rather than through an exception.

When a proposal appears incompatible with a fundamental principle, it should prompt a broader discussion within the development team. Fundamental principles should not be set aside through individual implementation decisions.

The charter should evolve alongside MapMap. While the fundamental principles are intended to remain relatively stable, the design guidelines may be revised as the software, its functionalities and its communities of users evolve.

***

## References and further reading

Barry, A. _MapMap User Experience Design Document_. MapMap v0.3.

Fitts, P. M. (1954). The information capacity of the human motor system in controlling the amplitude of movement. _Journal of Experimental Psychology_, 47(6), 381-391. <https://doi.org/10.1037/h0055392>

Hick, W. E. (1952). On the rate of gain of information. _Quarterly Journal of Experimental Psychology_, 4(1), 11-26. <https://doi.org/10.1080/17470215208416600>

Hyman, R. (1953). Stimulus information as a determinant of reaction time. _Journal of Experimental Psychology_, 45(3), 188-196. <https://doi.org/10.1037/h0056940>

Nielsen, J. _10 Usability Heuristics for User Interface Design_. Nielsen Norman Group. <https://www.nngroup.com/articles/ten-usability-heuristics/>

Nielsen Norman Group. _Jakob's Law of Internet User Experience_. <https://www.nngroup.com/videos/jakobs-law-internet-ux/>

Shneiderman, B. (1983). Direct manipulation: A step beyond programming languages. _Computer_, 16(8), 57-69. <https://doi.org/10.1109/MC.1983.1654471>
