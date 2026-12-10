<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Téléchargements

La fiche d'un jeu dans le *Catalogue* ajoute ses paquets aux **Téléchargements** : son jeu de base, ses mises à jour et ses contenus additionnels, chacun étant un paquet. Ils sont installés l'un après l'autre. Chaque paquet est installé à mesure qu'il arrive, lu sur le serveur par plages signées (les requêtes `Range` du client Lantern) : rien n'est écrit d'abord sur la carte SD, il ne prend donc pas de place en plus de son installation. Un paquet récupéré à l'avance (voir plus bas) est lu depuis son fichier sur la carte SD, que le client a vérifié d'après la taille et le SHA-256 du serveur à mesure qu'il s'écrivait, et qui est supprimé une fois le paquet installé.

## La file

Chaque jeu montre ses paquets, avec leur progression, leur vitesse et le temps restant ; les **Téléchargements** de la barre latérale indiquent combien il en reste et où ils en sont, depuis n'importe quel onglet.

- Ⓐ sur un jeu ou un paquet : le **Mettre en pause** ou le **Reprendre**, **Réessayer**, ou le **Retirer** (ce qu'il a déjà installé est supprimé).
- Les actions de la file : **Tout mettre en pause**, **Tout reprendre**, **Retirer les installés**.
- Un paquet déjà sur la console n'est pas réinstallé.

La file est gardée sur la carte SD (`sd:/config/playshelf/queue.json`). Un téléchargement interrompu (PlayShelf fermé, la console éteinte) est en pause au démarrage suivant, et son installation reprend là où elle s'était arrêtée une fois relancée.

## Quand un téléchargement s'arrête

Une connexion perdue ou un serveur qui ne peut pas répondre pour le moment : PlayShelf réessaie de lui-même trois fois, depuis là où il s'était arrêté, puis le paquet dit pourquoi il a échoué et quoi faire :

| Message | Que faire |
|---|---|
| connexion perdue, serveur indisponible | **Réessayer** une fois le serveur revenu. Un serveur à deux adresses : **Utiliser l'autre adresse du serveur**. |
| accès refusé | Le nom d'utilisateur ou le mot de passe : **Modifier le serveur**. |
| plus sur le serveur | Le paquet a été renommé ou déplacé : **Le chercher dans le catalogue** le retrouve. |
| clé du serveur non reconnue | Le serveur montre une autre clé : oubliez l'ancienne dans son profil, puis approuvez-le à nouveau. Voir [Certificats](servers.md#certificats). |
| espace libre insuffisant | Libérez de la place sur la carte SD, puis **Réessayer**. |
| paquet endommagé | Un contenu du paquet n'est pas ce qu'il devrait être : le fichier sur le serveur est peut-être endommagé. |

Un contenu qui n'est pas signé par Nintendo arrête son paquet : il a peut-être été modifié ou endommagé. **Installer quand même** continue, à vos risques.

## Les paquets NUP

Un serveur peut proposer un jeu en paquet **NUP**, le format que lisent les launchers de la Switch 2. PlayShelf n'en installe jamais : il le **télécharge dans le dossier `/Games/` de la carte SD**, et le launcher que vous avez installé (N Launcher, NX2 BreRun…) le lance.

- Activez **J'ai un launcher pour les paquets NUP** dans *Préférences › Téléchargements*. Tant que ce n'est pas fait, un NUP apparaît dans le Catalogue avec *Demande un launcher* et rien n'est téléchargé. Un jeu que le serveur propose à la fois en NUP et en paquet installable n'apparaît qu'une fois, en paquet installable.
- Le fichier est écrit sous le nom `/Games/<jeu> [<id>][v<version>].nup.part`, puis renommé une fois son SHA-256 conforme à celui du serveur : un téléchargement interrompu ne laisse rien qu'un launcher prenne pour un jeu complet, et reprend là où il s'était arrêté.
- Une carte FAT32 ne contient aucun fichier de 4 Gio ou plus : avec **Découper les gros paquets NUP en parties** activé (par défaut), un paquet plus gros est écrit en parties `….nup.001`, `….nup.002`… que les launchers lisent ensemble. La console ne dit pas quel système de fichiers a la carte : désactivez-le pour une carte exFAT afin d'avoir un seul fichier.
- Une version plus récente du même jeu ne remplace les anciens fichiers qu'une fois complète et vérifiée. **Retirer de Games** (sur la page du jeu) supprime les fichiers, jamais les sauvegardes du launcher.
- La liste de ce qui a été déposé est `sd:/config/playshelf/placed.json`. Rien n'est installé : le jeu n'est pas dans la liste de la console.

## Réglages

Sous la file, et dans [`config.json`](../config.md) :

- **Rester éveillé pendant les téléchargements** : la console ne se met pas en veille d'elle-même pendant les téléchargements (activé par défaut).
- **Partager les homebrews avec le réseau** (désactivé par défaut) : voir [Serveurs › Homebrews](servers.md#homebrews).
- **Connexions par téléchargement**, de 1 à 8 (4 par défaut) : combien de requêtes fait à la fois *Installer depuis une URL* (*À propos › Développeur*), chacune pour un morceau de 4 Mo du paquet. Les paquets d'un serveur de bibliothèque arrivent par une seule connexion, reprise là où elle s'était arrêtée.
- **Télécharger à l'avance** : pendant qu'un paquet s'installe, le suivant ou les deux suivants sont récupérés sur la carte SD, quand elle a la place pour eux et pour leur installation ; leur installation part alors du fichier. Chacun occupe deux fois sa taille sur la carte SD jusqu'à son installation (désactivé par défaut).
- **J'ai un launcher pour les paquets NUP** (désactivé par défaut) et **Découper les gros paquets NUP en parties** (activé par défaut) : voir *Les paquets NUP* plus haut.

## Avant la première installation

Les jeux installés ainsi ont besoin de sys-patch ou de sigpatches pour démarrer. Quand PlayShelf ne trouve ni l'un ni les autres sur la console, il le dit avant d'installer et demande s'il faut continuer.

Retour au [README](../../README.md).
