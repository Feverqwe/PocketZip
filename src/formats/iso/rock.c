// SPDX-License-Identifier: GPL-2.0
/*
 *  linux/fs/isofs/rock.c
 *
 *  (C) 1992, 1993  Eric Youngdale
 *
 *  Rock Ridge Extensions to iso9660
 */

#include "formats/iso/isofs.h"
#include "rock.h"

/*
 * These functions are designed to read the system areas of a directory record
 * and extract relevant information.  There are different functions provided
 * depending upon what information we need at the time.  One function fills
 * out an inode structure, a second one extracts a filename, a third one
 * returns a symbolic link name, and a fourth one returns the extent number
 * for the file.
 */

#define SIG(A,B) ((A) | ((B) << 8))	/* isonum_721() */

struct rock_state {
	void *buffer;
	unsigned char *chr;
	int len;
	int cont_size;
	int cont_extent;
	int cont_offset;
	int cont_loops;
	struct inode *inode;
};

/*
 * This is a way of ensuring that we have something in the system
 * use fields that is compatible with Rock Ridge.  Return zero on success.
 */

static int check_sp(struct rock_ridge *rr, struct inode *inode)
{
	if (rr->u.SP.magic[0] != 0xbe)
		return -1;
	if (rr->u.SP.magic[1] != 0xef)
		return -1;
	ISOFS_SB(inode->i_sb)->s_rock_offset = rr->u.SP.skip;
	return 0;
}

static void setup_rock_ridge(struct iso_directory_record *de,
			struct inode *inode, struct rock_state *rs)
{
	/* The 7-Zip reader already bounded/aligned the System Use area. */
	rs->len = (int)de->system_use_size;
	rs->chr = (unsigned char *)de->system_use;

	if (ISOFS_SB(inode->i_sb)->s_rock_offset != -1) {
		/* Unlike a kernel block, this archive span owns only its SU bytes. */
		if (rs->len <= ISOFS_SB(inode->i_sb)->s_rock_offset) {
			rs->len = 0;
			return;
		}
		rs->len -= ISOFS_SB(inode->i_sb)->s_rock_offset;
		rs->chr += ISOFS_SB(inode->i_sb)->s_rock_offset;
		if (rs->len < 0)
			rs->len = 0;
	}
}

static void init_rock_state(struct rock_state *rs, struct inode *inode)
{
	memset(rs, 0, sizeof(*rs));
	rs->inode = inode;
}

/* Maximum number of Rock Ridge continuation entries */
#define RR_MAX_CE_ENTRIES 32

/*
 * Returns 0 if the caller should continue scanning, 1 if the scan must end
 * and -ve on error.
 */
static int rock_continue(struct rock_state *rs)
{
	int ret = 1;
	int blocksize = 1 << rs->inode->i_blkbits;
	const int min_de_size = offsetof(struct rock_ridge, u);

	kfree(rs->buffer);
	rs->buffer = NULL;

	if ((unsigned)rs->cont_offset > blocksize - min_de_size ||
	    (unsigned)rs->cont_size > blocksize ||
	    (unsigned)(rs->cont_offset + rs->cont_size) > blocksize) {
		printk(KERN_NOTICE "rock: corrupted directory entry. "
			"extent=%d, offset=%d, size=%d\n",
			rs->cont_extent, rs->cont_offset, rs->cont_size);
		ret = -EIO;
		goto out;
	}

	if ((unsigned)rs->cont_extent >= ISOFS_SB(rs->inode->i_sb)->s_nzones) {
		printk(KERN_NOTICE "rock: corrupted directory entry. "
			"extent=%u out of volume (nzones=%lu)\n",
			(unsigned)rs->cont_extent,
			ISOFS_SB(rs->inode->i_sb)->s_nzones);
		ret = -EIO;
		goto out;
	}

	if (rs->cont_extent) {
		struct buffer_head *bh;

		rs->buffer = kmalloc(rs->cont_size, GFP_KERNEL);
		if (!rs->buffer) {
			ret = -ENOMEM;
			goto out;
		}
		ret = -EIO;
		if (++rs->cont_loops >= RR_MAX_CE_ENTRIES)
			goto out;
		bh = sb_bread(rs->inode->i_sb, rs->cont_extent);
		if (bh) {
			memcpy(rs->buffer, bh->b_data + rs->cont_offset,
					rs->cont_size);
			put_bh(bh);
			rs->chr = rs->buffer;
			rs->len = rs->cont_size;
			rs->cont_extent = 0;
			rs->cont_size = 0;
			rs->cont_offset = 0;
			return 0;
		}
		printk("Unable to read rock-ridge attributes\n");
	}
out:
	kfree(rs->buffer);
	rs->buffer = NULL;
	return ret;
}

/*
 * We think there's a record of type `sig' at rs->chr.  Parse the signature
 * and make sure that there's really room for a record of that type.
 */
static int rock_check_overflow(struct rock_state *rs, int sig)
{
	int len;

	switch (sig) {
	case SIG('S', 'P'):
		len = sizeof(struct SU_SP_s);
		break;
	case SIG('C', 'E'):
		len = sizeof(struct SU_CE_s);
		break;
	case SIG('E', 'R'):
		len = sizeof(struct SU_ER_s);
		break;
	case SIG('R', 'R'):
		len = sizeof(struct RR_RR_s);
		break;
	case SIG('P', 'X'):
		len = sizeof(struct RR_PX_s);
		break;
	case SIG('P', 'N'):
		len = sizeof(struct RR_PN_s);
		break;
	case SIG('S', 'L'):
		len = sizeof(struct RR_SL_s);
		break;
	case SIG('N', 'M'):
		len = sizeof(struct RR_NM_s);
		break;
	case SIG('C', 'L'):
		len = sizeof(struct RR_CL_s);
		break;
	case SIG('P', 'L'):
		len = sizeof(struct RR_PL_s);
		break;
	case SIG('T', 'F'):
		len = sizeof(struct RR_TF_s);
		break;
	case SIG('Z', 'F'):
		len = sizeof(struct RR_ZF_s);
		break;
	default:
		len = 0;
		break;
	}
	len += offsetof(struct rock_ridge, u);
	if (len > rs->len) {
		printk(KERN_NOTICE "rock: directory entry would overflow "
				"storage\n");
		printk(KERN_NOTICE "rock: sig=0x%02x, size=%d, remaining=%d\n",
				sig, len, rs->len);
		return -EIO;
	}
	return 0;
}

/*
 * return length of name field; 0: not found, -1: to be ignored
 */
static int get_rock_ridge_filename(struct iso_directory_record *de,
			    char *retname, int retname_size, struct inode *inode)
{
	struct rock_state rs;
	struct rock_ridge *rr;
	int sig;
	int retnamlen = 0;
	int truncate = 0;
	int ret = 0;
	char *p;
	int len;

	if (!ISOFS_SB(inode->i_sb)->s_rock)
		return 0;
	*retname = 0;

	init_rock_state(&rs, inode);
	setup_rock_ridge(de, inode, &rs);
repeat:

	while (rs.len > 2) { /* There may be one byte for padding somewhere */
		rr = (struct rock_ridge *)rs.chr;
		/*
		 * Ignore rock ridge info if rr->len is out of range, but
		 * don't return -EIO because that would make the file
		 * invisible.
		 */
		if (rr->len < 3)
			goto out;	/* Something got screwed up here */
		sig = isonum_721(rs.chr);
		if (rock_check_overflow(&rs, sig))
			goto eio;
		rs.chr += rr->len;
		rs.len -= rr->len;
		/*
		 * As above, just ignore the rock ridge info if rr->len
		 * is bogus.
		 */
		if (rs.len < 0)
			goto out;	/* Something got screwed up here */

		switch (sig) {
		case SIG('R', 'R'):
			if ((rr->u.RR.flags[0] & RR_NM) == 0)
				goto out;
			break;
		case SIG('S', 'P'):
			if (check_sp(rr, inode))
				goto out;
			break;
		case SIG('C', 'E'):
			rs.cont_extent = isonum_733(rr->u.CE.extent);
			rs.cont_offset = isonum_733(rr->u.CE.offset);
			rs.cont_size = isonum_733(rr->u.CE.size);
			break;
		case SIG('N', 'M'):
			if (truncate)
				break;
			if (rr->len < 5)
				break;
			/*
			 * If the flags are 2 or 4, this indicates '.' or '..'.
			 * We don't want to do anything with this, because it
			 * screws up the code that calls us.  We don't really
			 * care anyways, since we can just use the non-RR
			 * name.
			 */
			if (rr->u.NM.flags & 6)
				break;

			if (rr->u.NM.flags & ~1) {
				printk("Unsupported NM flag settings (%d)\n",
					rr->u.NM.flags);
				break;
			}
			len = rr->len - 5;
			if (retnamlen + len >= retname_size) {
				truncate = 1;
				break;
			}
			p = memchr(rr->u.NM.name, '\0', len);
			if (unlikely(p))
				len = p - rr->u.NM.name;
			memcpy(retname + retnamlen, rr->u.NM.name, len);
			retnamlen += len;
			retname[retnamlen] = '\0';
			break;
		case SIG('R', 'E'):
			kfree(rs.buffer);
			return -1;
		default:
			break;
		}
	}
	ret = rock_continue(&rs);
	if (ret == 0)
		goto repeat;
	if (ret == 1)
		return retnamlen; /* If 0, this file did not have a NM field */
out:
	kfree(rs.buffer);
	return ret;
eio:
	ret = -EIO;
	goto out;
}

#define RR_REGARD_XA 1
#define RR_RELOC_DE 2

static int
parse_rock_ridge_inode_internal(struct iso_directory_record *de,
				struct inode *inode, int flags)
{
	int symlink_len = 0;
	int cnt, sig;
	unsigned int reloc_block;
	struct inode *reloc;
	struct rock_ridge *rr;
	int rootflag;
	struct rock_state rs;
	int ret = 0;

	if (!ISOFS_SB(inode->i_sb)->s_rock)
		return 0;

	init_rock_state(&rs, inode);
	setup_rock_ridge(de, inode, &rs);
	if (flags & RR_REGARD_XA) {
		if (rs.len < 14)
			rs.len = 0;
		else {
			rs.chr += 14;
			rs.len -= 14;
		}
	}

repeat:
	while (rs.len > 2) { /* There may be one byte for padding somewhere */
		rr = (struct rock_ridge *)rs.chr;
		/*
		 * Ignore rock ridge info if rr->len is out of range, but
		 * don't return -EIO because that would make the file
		 * invisible.
		 */
		if (rr->len < 3)
			goto out;	/* Something got screwed up here */
		sig = isonum_721(rs.chr);
		if (rock_check_overflow(&rs, sig))
			goto eio;
		rs.chr += rr->len;
		rs.len -= rr->len;
		/*
		 * As above, just ignore the rock ridge info if rr->len
		 * is bogus.
		 */
		if (rs.len < 0)
			goto out;	/* Something got screwed up here */

		switch (sig) {
#ifndef CONFIG_ZISOFS		/* No flag for SF or ZF */
		case SIG('R', 'R'):
			if ((rr->u.RR.flags[0] &
			     (RR_PX | RR_TF | RR_SL | RR_CL)) == 0)
				goto out;
			break;
#endif
		case SIG('S', 'P'):
			if (check_sp(rr, inode))
				goto out;
			break;
		case SIG('C', 'E'):
			rs.cont_extent = isonum_733(rr->u.CE.extent);
			rs.cont_offset = isonum_733(rr->u.CE.offset);
			rs.cont_size = isonum_733(rr->u.CE.size);
			break;
		case SIG('E', 'R'):
			/* Invalid length of ER tag id? */
			if (rr->u.ER.len_id + offsetof(struct rock_ridge, u.ER.data) > rr->len)
				goto out;
			ISOFS_SB(inode->i_sb)->s_rock = 1;
			printk(KERN_DEBUG "ISO 9660 Extensions: ");
			{
				int p;
				for (p = 0; p < rr->u.ER.len_id; p++)
					printk(KERN_CONT "%c", rr->u.ER.data[p]);
			}
			printk(KERN_CONT "\n");
			break;
		case SIG('P', 'X'):
			inode->i_mode = isonum_733(rr->u.PX.mode);
			set_nlink(inode, isonum_733(rr->u.PX.n_links));
			i_uid_write(inode, isonum_733(rr->u.PX.uid));
			i_gid_write(inode, isonum_733(rr->u.PX.gid));
			break;
		case SIG('P', 'N'):
			{
				int high, low;
				high = isonum_733(rr->u.PN.dev_high);
				low = isonum_733(rr->u.PN.dev_low);
				/*
				 * The Rock Ridge standard specifies that if
				 * sizeof(dev_t) <= 4, then the high field is
				 * unused, and the device number is completely
				 * stored in the low field.  Some writers may
				 * ignore this subtlety,
				 * and as a result we test to see if the entire
				 * device number is
				 * stored in the low field, and use that.
				 */
				if ((low & ~0xff) && high == 0) {
					inode->i_rdev =
					    MKDEV(low >> 8, low & 0xff);
				} else {
					inode->i_rdev =
					    MKDEV(high, low);
				}
			}
			break;
		case SIG('T', 'F'): {
			int flags, size, slen;

			flags = rr->u.TF.flags & TF_LONG_FORM ? ISO_DATE_LONG_FORM : 0;
			size = rr->u.TF.flags & TF_LONG_FORM ? 17 : 7;
			slen = rr->len - 5;
			/*
			 * Some RRIP writers incorrectly place ctime in the
			 * TF_CREATE field. Try to handle this correctly for
			 * either case.
			 */
			/* Rock ridge never appears on a High Sierra disk */
			cnt = 0;
			if ((rr->u.TF.flags & TF_CREATE) && size <= slen) {
				inode_set_ctime_to_ts(inode,
						iso_date(rr->u.TF.data + size * cnt++, flags));
				slen -= size;
			}
			if ((rr->u.TF.flags & TF_MODIFY) && size <= slen) {
				inode_set_mtime_to_ts(inode,
						iso_date(rr->u.TF.data + size * cnt++, flags));
				slen -= size;
			}
			if ((rr->u.TF.flags & TF_ACCESS) && size <= slen) {
				inode_set_atime_to_ts(inode,
						iso_date(rr->u.TF.data + size * cnt++, flags));
				slen -= size;
			}
			if ((rr->u.TF.flags & TF_ATTRIBUTES) && size <= slen) {
				inode_set_ctime_to_ts(inode,
						iso_date(rr->u.TF.data + size * cnt++, flags));
				slen -= size;
			}
			break;
		}
		case SIG('S', 'L'):
			{
				int slen;
				struct SL_component *slp;
				struct SL_component *oldslp;
				slen = rr->len - 5;
				slp = &rr->u.SL.link;
				inode->i_size = symlink_len;
				while (slen > 1) {
					rootflag = 0;
					/* keep the component within the SL record */
					if (slp->len + 2 > slen)
						goto eio;
					switch (slp->flags & ~1) {
					case 0:
						inode->i_size +=
						    slp->len;
						break;
					case 2:
						inode->i_size += 1;
						break;
					case 4:
						inode->i_size += 2;
						break;
					case 8:
						rootflag = 1;
						inode->i_size += 1;
						break;
					default:
						printk("Symlink component flag "
							"not implemented\n");
					}
					slen -= slp->len + 2;
					oldslp = slp;
					slp = (struct SL_component *)
						(((char *)slp) + slp->len + 2);

					if (slen < 2) {
						if (((rr->u.SL.
						      flags & 1) != 0)
						    &&
						    ((oldslp->
						      flags & 1) == 0))
							inode->i_size +=
							    1;
						break;
					}

					/*
					 * If this component record isn't
					 * continued, then append a '/'.
					 */
					if (!rootflag
					    && (oldslp->flags & 1) == 0)
						inode->i_size += 1;
				}
			}
			symlink_len = inode->i_size;
			break;
		case SIG('R', 'E'):
			printk(KERN_WARNING "Attempt to read inode for "
					"relocated directory\n");
			goto out;
		case SIG('C', 'L'):
			if (flags & RR_RELOC_DE) {
				printk(KERN_ERR
				       "ISOFS: Recursive directory relocation "
				       "is not supported\n");
				goto eio;
			}
			reloc_block = isonum_733(rr->u.CL.location);
			if (reloc_block == ISOFS_I(inode)->i_iget5_block &&
			    ISOFS_I(inode)->i_iget5_offset == 0) {
				printk(KERN_ERR
				       "ISOFS: Directory relocation points to "
				       "itself\n");
				goto eio;
			}
			ISOFS_I(inode)->i_first_extent = reloc_block;
			reloc = isofs_iget_reloc(inode->i_sb, reloc_block, 0);
			if (IS_ERR(reloc)) {
				ret = PTR_ERR(reloc);
				goto out;
			}
			inode->i_mode = reloc->i_mode;
			set_nlink(inode, reloc->i_nlink);
			inode->i_uid = reloc->i_uid;
			inode->i_gid = reloc->i_gid;
			inode->i_rdev = reloc->i_rdev;
			inode->i_size = reloc->i_size;
			inode->i_blocks = reloc->i_blocks;
			inode_set_atime_to_ts(inode, inode_get_atime(reloc));
			inode_set_ctime_to_ts(inode, inode_get_ctime(reloc));
			inode_set_mtime_to_ts(inode, inode_get_mtime(reloc));
			iput(reloc);
			break;
#ifdef CONFIG_ZISOFS
		case SIG('Z', 'F'): {
			int algo;

			if (ISOFS_SB(inode->i_sb)->s_nocompress)
				break;
			algo = isonum_721(rr->u.ZF.algorithm);
			if (algo == SIG('p', 'z')) {
				int block_shift =
					isonum_711(&rr->u.ZF.parms[1]);
				if (block_shift > 17) {
					printk(KERN_WARNING "isofs: "
						"Can't handle ZF block "
						"size of 2^%d\n",
						block_shift);
				} else {
					/*
					 * Note: we don't change
					 * i_blocks here
					 */
					ISOFS_I(inode)->i_file_format =
						isofs_file_compressed;
					/*
					 * Parameters to compression
					 * algorithm (header size,
					 * block size)
					 */
					ISOFS_I(inode)->i_format_parm[0] =
						isonum_711(&rr->u.ZF.parms[0]);
					ISOFS_I(inode)->i_format_parm[1] =
						isonum_711(&rr->u.ZF.parms[1]);
					inode->i_size =
					    isonum_733(rr->u.ZF.
						       real_size);
				}
			} else {
				printk(KERN_WARNING
				       "isofs: Unknown ZF compression "
						"algorithm: %c%c\n",
				       rr->u.ZF.algorithm[0],
				       rr->u.ZF.algorithm[1]);
			}
			break;
		}
#endif
		default:
			break;
		}
	}
	ret = rock_continue(&rs);
	if (ret == 0)
		goto repeat;
	if (ret == 1)
		ret = 0;
out:
	kfree(rs.buffer);
	return ret;
eio:
	ret = -EIO;
	goto out;
}

static char *get_symlink_chunk(char *rpnt, struct rock_ridge *rr, char *plimit)
{
	int slen;
	int rootflag;
	struct SL_component *oldslp;
	struct SL_component *slp;
	slen = rr->len - 5;
	slp = &rr->u.SL.link;
	while (slen > 1) {
		rootflag = 0;
		/*
		 * A component is slp->len + 2 bytes (a two-byte header plus
		 * len bytes of text).  If it does not fit in the bytes left in
		 * the SL record the record is malformed: fail like the plimit
		 * checks below so readlink() returns -EIO, not a truncated path.
		 */
		if (slp->len + 2 > slen)
			return NULL;
		switch (slp->flags & ~1) {
		case 0:
			if (slp->len > plimit - rpnt)
				return NULL;
			memcpy(rpnt, slp->text, slp->len);
			rpnt += slp->len;
			break;
		case 2:
			if (rpnt >= plimit)
				return NULL;
			*rpnt++ = '.';
			break;
		case 4:
			if (2 > plimit - rpnt)
				return NULL;
			*rpnt++ = '.';
			*rpnt++ = '.';
			break;
		case 8:
			if (rpnt >= plimit)
				return NULL;
			rootflag = 1;
			*rpnt++ = '/';
			break;
		default:
			printk("Symlink component flag not implemented (%d)\n",
			       slp->flags);
		}
		slen -= slp->len + 2;
		oldslp = slp;
		slp = (struct SL_component *)((char *)slp + slp->len + 2);

		if (slen < 2) {
			/*
			 * If there is another SL record, and this component
			 * record isn't continued, then add a slash.
			 */
			if ((!rootflag) && (rr->u.SL.flags & 1) &&
			    !(oldslp->flags & 1)) {
				if (rpnt >= plimit)
					return NULL;
				*rpnt++ = '/';
			}
			break;
		}

		/*
		 * If this component record isn't continued, then append a '/'.
		 */
		if (!rootflag && !(oldslp->flags & 1)) {
			if (rpnt >= plimit)
				return NULL;
			*rpnt++ = '/';
		}
	}
	return rpnt;
}

int parse_rock_ridge_inode(struct iso_directory_record *de, struct inode *inode,
			   int relocated)
{
	int flags = relocated ? RR_RELOC_DE : 0;
	int result = parse_rock_ridge_inode_internal(de, inode, flags);

	/*
	 * if rockridge flag was reset and we didn't look for attributes
	 * behind eventual XA attributes, have a look there
	 */
	if ((ISOFS_SB(inode->i_sb)->s_rock_offset == -1)
	    && (ISOFS_SB(inode->i_sb)->s_rock == 2)) {
		result = parse_rock_ridge_inode_internal(de, inode,
							 flags | RR_REGARD_XA);
	}
	return result;
}

/* Archive projection of rock_ridge_symlink_read_folio: the caller already
 * owns the bounded directory record; no folio/page-cache lifetime is needed. */
static int rock_ridge_symlink_read_folio(struct iso_directory_record *raw_de,
                                   struct inode *inode, char *link)
{
    char *rpnt = link;
    int sig, ret;
    struct rock_ridge *rr;
    struct rock_state rs;
    init_rock_state(&rs, inode);
    setup_rock_ridge(raw_de, inode, &rs);
repeat:
	while (rs.len > 2) { /* There may be one byte for padding somewhere */
		rr = (struct rock_ridge *)rs.chr;
		if (rr->len < 3)
			goto out;	/* Something got screwed up here */
		sig = isonum_721(rs.chr);
		if (rock_check_overflow(&rs, sig))
			goto out;
		rs.chr += rr->len;
		rs.len -= rr->len;
		if (rs.len < 0)
			goto out;	/* corrupted isofs */

		switch (sig) {
		case SIG('R', 'R'):
			if ((rr->u.RR.flags[0] & RR_SL) == 0)
				goto out;
			break;
		case SIG('S', 'P'):
			if (check_sp(rr, inode))
				goto out;
			break;
		case SIG('S', 'L'):
			rpnt = get_symlink_chunk(rpnt, rr,
						 link + (PAGE_SIZE - 1));
			if (rpnt == NULL)
				goto out;
			break;
		case SIG('C', 'E'):
			/* This tells is if there is a continuation record */
			rs.cont_extent = isonum_733(rr->u.CE.extent);
			rs.cont_offset = isonum_733(rr->u.CE.offset);
			rs.cont_size = isonum_733(rr->u.CE.size);
			break;
		default:
			break;
		}
	}
	ret = rock_continue(&rs);
	if (ret == 0)
		goto repeat;
	if (ret < 0)
		goto fail;

    if (rpnt == link)
        goto fail;
    *rpnt = '\0';
    return 0;
out:
    kfree(rs.buffer);
fail:
    return -EIO;
}

static int read_rock_record(struct pocketzip_iso_state *state,
                      const struct pocketzip_iso_record *record, int relocated,
                      struct pocketzip_iso_inode *output, char name[256], char link[4096],
                      int capture_name)
{
    struct super_block sb;
    struct pocketzip_iso_record de = *record;
    int res;
    memset(&sb, 0, sizeof(sb));
    sb.state = state;
    sb.s_rock = state->rock;
    sb.s_rock_offset = state->rock_offset;
    sb.s_nocompress = state->nocompress;
    sb.s_nzones = state->volume_blocks;
    sb.block_size = state->block_size;
    memset(output, 0, sizeof(*output));
    output->i_sb = &sb;
    while ((1U << output->i_blkbits) < state->block_size) output->i_blkbits++;
    output->i_mode = (record->flags & 2) ? 0040555 : 0100555;
    output->i_nlink = 1;
    output->i_size = record->size;
    if (state->cruft)
        output->i_size &= 0x00ffffff;
    output->i_blocks = (output->i_size + 511) >> 9;
    output->i_first_extent = (uint32_t)record->block;
    output->i_iget5_block = record->record_block;
    output->i_iget5_offset = record->record_offset;
    output->mtime = output->atime = output->ctime = iso_date(de.date, 0);
    name[0] = link[0] = 0;
    res = parse_rock_ridge_inode(&de, output, relocated);
    if (!res && capture_name) {
        res = get_rock_ridge_filename(&de, name, NAME_MAX + 1, output);
        if (res > 0) res = 0;
        if (!res && (output->i_mode & 0170000) == 0120000)
            res = rock_ridge_symlink_read_folio(&de, output, link);
    }
    state->rock = sb.s_rock;
    state->rock_offset = sb.s_rock_offset;
    output->i_sb = NULL;
    return sb.error ? sb.error : res;
}

int pocketzip_iso_rock(struct pocketzip_iso_state *state,
                      const struct pocketzip_iso_record *record, int relocated,
                      struct pocketzip_iso_inode *output, char name[256], char link[4096])
{
    return read_rock_record(state, record, relocated, output, name, link, 1);
}

int pocketzip_iso_rock_name(struct pocketzip_iso_state *state,
                          const struct pocketzip_iso_record *record, char name[256])
{
    struct super_block sb;
    struct inode node;
    struct pocketzip_iso_record de = *record;
    int result;
    memset(&sb, 0, sizeof(sb));
    memset(&node, 0, sizeof(node));
    sb.state = state;
    sb.s_rock = state->rock;
    sb.s_rock_offset = state->rock_offset;
    sb.s_nzones = state->volume_blocks;
    sb.block_size = state->block_size;
    node.i_sb = &sb;
    while ((1U << node.i_blkbits) < state->block_size) node.i_blkbits++;
    name[0] = 0;
    result = get_rock_ridge_filename(&de, name, NAME_MAX + 1, &node);
    state->rock = sb.s_rock;
    state->rock_offset = sb.s_rock_offset;
    return sb.error ? sb.error : result;
}

/* isofs_read_inode projection for normalized directory identity. The original
 * Level 3 scan supplies sections; VFS page mapping/publication is omitted. */
static int read_directory_inode(struct pocketzip_iso_state *state, uint32_t block,
                                 int relocated,
                                 struct pocketzip_iso_inode *output,
                                 struct pocketzip_iso_section *sections, unsigned *count)
{
    unsigned char data[2048];
    struct pocketzip_iso_record record;
    const pocketzip_iso_disk_record *de = (const pocketzip_iso_disk_record *)data;
    struct super_block sb;
    struct inode scan;
    char name[256], link[4096];
    unsigned size, su;
    int result;
    *count = 0;
    if (block >= state->volume_blocks ||
        (state->block_size != 512 && state->block_size != 1024 && state->block_size != 2048) ||
        state->read(state->context, (uint64_t)block * state->block_size, data, state->block_size))
        return -EIO;
    size = isonum_711(de->length);
    if (size < sizeof(*de) + 1 || size > state->block_size ||
        isonum_711(de->name_len) != 1 || de->name[0] != 0 || !(isonum_711(de->flags) & 2))
        return -EIO;
    su = sizeof(*de) + isonum_711(de->name_len);
    if (su & 1) su++;
    if (size < su) return -EIO;
    record.system_use = data + su;
    record.system_use_size = size - su;
    memcpy(record.date, de->date, sizeof(de->date));
    record.flags = isonum_711(de->flags);
    record.size = isonum_733(de->size);
    record.block = (uint64_t)isonum_733(de->extent) + isonum_711(de->ext_attr_length);
    if (record.block >= state->volume_blocks)
        return -EIO;
    record.record_block = block;
    record.record_offset = 0;
    memset(&sb, 0, sizeof(sb));
    memset(&scan, 0, sizeof(scan));
    sb.state = state;
    sb.block_size = state->block_size;
    sb.s_nzones = state->volume_blocks;
    scan.i_sb = &sb;
    scan.i_iget5_block = block;
    scan.i_section_size = (uint32_t)record.size;
    while ((1U << scan.i_blkbits) < state->block_size) scan.i_blkbits++;
    if (record.flags & 0x80) {
        result = isofs_read_level3_size(&scan, sections, count);
        if (result) return result;
        record.size = scan.i_size;
    } else {
        *count = 1;
        if (sections) {
            sections[0].block = record.block;
            sections[0].size = (uint32_t)record.size;
            sections[0].gap = de->interleave[0];
        }
    }
    result = read_rock_record(state, &record, relocated, output, name, link, 0);
    output->i_section_size = scan.i_section_size;
    output->i_next_section_block = scan.i_next_section_block;
    output->i_next_section_offset = scan.i_next_section_offset;
    return result;
}

int pocketzip_iso_relocated(struct pocketzip_iso_state *state, uint32_t block,
                            struct pocketzip_iso_inode *output)
{
    unsigned count;
    return read_directory_inode(state, block, 1, output, NULL, &count);
}

int pocketzip_iso_directory(struct pocketzip_iso_state *state, uint32_t block,
                           struct pocketzip_iso_inode *output,
                           struct pocketzip_iso_section *sections, unsigned *count)
{
    uint64_t total = 0;
    unsigned i;
    int result = read_directory_inode(state, block, 0, output, sections, count);
    if (result) return result;
    if ((output->i_mode & 0170000) != 0040000 || output->i_file_format != isofs_file_normal)
        return -EIO;
    if (sections[0].block != output->i_first_extent) {
        struct pocketzip_iso_inode relocated;
        result = read_directory_inode(state, output->i_first_extent, 1,
                                      &relocated, sections, count);
        if (result) return result;
    }
    for (i = 0; i < *count; ++i) total += sections[i].size;
    if (state->cruft && output->i_size < total) {
        uint64_t remaining = output->i_size;
        for (i = 0; i < *count; ++i) {
            if (sections[i].size > remaining) sections[i].size = (uint32_t)remaining;
            remaining -= sections[i].size;
            if (!remaining) {
                *count = i + 1;
                break;
            }
        }
        return 0;
    }
    return total == output->i_size ? 0 : -EIO;
}
